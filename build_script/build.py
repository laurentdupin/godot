#!/usr/bin/env python3
"""Bootstrap a cached build environment and build Godot on desktop hosts."""

from __future__ import annotations

import argparse
import importlib.util
import json
import os
import platform as host_platform
import re
import shlex
import subprocess
import sys
from dataclasses import asdict, dataclass, replace

from pathlib import Path
from typing import Sequence

import android_toolchain
import embedded_exports

SCRIPT_DIRECTORY = Path(__file__).resolve().parent
GODOT_ROOT = SCRIPT_DIRECTORY.parent
_platform_spec = importlib.util.spec_from_file_location(
    "hcsr_platform", GODOT_ROOT / "modules/html_css/hcsr_platform.py"
)
_platform_helpers = importlib.util.module_from_spec(_platform_spec)
_platform_spec.loader.exec_module(_platform_helpers)
VIRTUAL_ENVIRONMENT = SCRIPT_DIRECTORY / ".venv"
CACHE_DIRECTORY = SCRIPT_DIRECTORY / ".cache"
PIP_CACHE_DIRECTORY = CACHE_DIRECTORY / "pip"
SCONS_CACHE_DIRECTORY = CACHE_DIRECTORY / "scons"
SETTINGS_PATH = SCRIPT_DIRECTORY / "settings.json"
SCONS_VERSION = "4.10.1"
SETTINGS_VERSION = 2
TARGETS = ("editor", "template_debug", "template_release")
ARCHITECTURES = ("x86_64", "arm64", "x86_32")
HTML_CSS_RENDERERS = ("hcsr_newest", "hcsr_newest_dll", "none")
ANDROID_EXPORTS = {"none": (), "arm32": ("arm32",), "arm64": ("arm64",), "both": ("arm32", "arm64")}


@dataclass
class BuildSettings:
    version: int = SETTINGS_VERSION
    architecture: str = "x86_64"
    target: str = "editor"
    mono: bool = True
    html_css_renderer: str = "hcsr_newest"
    angle: bool = False
    developer_build: bool = False
    suffix: str = ""
    jobs: int = 1
    cache_limit_gib: int = 20
    windows_exports: str = "none"
    player_hcsr: str = "static"
    android_exports: str = "none"
    unix_exports: str = "none"


def detect_godot_platform() -> str:
    if sys.platform == "win32":
        return "windows"
    if sys.platform == "darwin":
        return "macos"
    if sys.platform.startswith("linux"):
        return "linuxbsd"
    raise RuntimeError("This build script supports Windows, macOS, and Linux hosts only.")


def detect_architecture() -> str:
    machine = host_platform.machine().lower()
    if machine in ("amd64", "x86_64"):
        return "x86_64"
    if machine in ("arm64", "aarch64"):
        return "arm64"
    if machine in ("x86", "i386", "i686"):
        return "x86_32"
    return "x86_64"


def default_settings() -> BuildSettings:
    return BuildSettings(
        architecture=detect_architecture(),
        jobs=max(1, min(os.cpu_count() or 1, 32)),
    )


def load_settings() -> BuildSettings:
    defaults = default_settings()
    if not SETTINGS_PATH.is_file():
        return defaults

    try:
        raw_settings = json.loads(SETTINGS_PATH.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        print(f"Ignoring invalid saved settings: {error}", file=sys.stderr)
        return defaults

    if not isinstance(raw_settings, dict) or raw_settings.get("version") != SETTINGS_VERSION:
        return defaults

    settings = BuildSettings()
    for field_name in asdict(settings):
        if field_name in raw_settings:
            setattr(settings, field_name, raw_settings[field_name])

    if settings.architecture not in ARCHITECTURES:
        settings.architecture = defaults.architecture
    if settings.target not in TARGETS:
        settings.target = defaults.target
    settings.mono = bool(settings.mono)
    if settings.html_css_renderer not in HTML_CSS_RENDERERS:
        settings.html_css_renderer = defaults.html_css_renderer
    settings.angle = bool(settings.angle)
    settings.developer_build = bool(settings.developer_build)
    if not isinstance(settings.suffix, str) or not is_valid_suffix(settings.suffix):
        settings.suffix = defaults.suffix
    if not isinstance(settings.jobs, int) or isinstance(settings.jobs, bool):
        settings.jobs = defaults.jobs
    settings.jobs = max(1, min(settings.jobs, 256))
    if not isinstance(settings.cache_limit_gib, int) or isinstance(settings.cache_limit_gib, bool):
        settings.cache_limit_gib = defaults.cache_limit_gib
    settings.cache_limit_gib = max(0, min(settings.cache_limit_gib, 1024))
    return settings


def save_settings(settings: BuildSettings) -> None:
    SETTINGS_PATH.write_text(json.dumps(asdict(settings), indent=2) + "\n", encoding="utf-8")


def virtual_environment_python() -> Path:
    if sys.platform == "win32":
        return VIRTUAL_ENVIRONMENT / "Scripts" / "python.exe"
    return VIRTUAL_ENVIRONMENT / "bin" / "python"


def query_scons_version(python_executable: Path) -> str | None:
    completed = subprocess.run(
        [str(python_executable), "-c", "import SCons; print(SCons.__version__)"],
        cwd=GODOT_ROOT,
        capture_output=True,
        text=True,
        check=False,
    )
    if completed.returncode != 0:
        return None
    return completed.stdout.strip()


def has_python_module(python_executable: Path, module: str) -> bool:
    completed = subprocess.run(
        [str(python_executable), "-c", f"import {module}"],
        cwd=GODOT_ROOT,
        capture_output=True,
        check=False,
    )
    return completed.returncode == 0


def bootstrap_virtual_environment() -> Path:
    python_executable = virtual_environment_python()
    if not python_executable.is_file():
        print(f"Creating Python virtual environment: {VIRTUAL_ENVIRONMENT}", flush=True)
        completed = subprocess.run(
            [sys.executable, "-m", "venv", str(VIRTUAL_ENVIRONMENT)],
            cwd=GODOT_ROOT,
            check=False,
        )
        if completed.returncode != 0 or not python_executable.is_file():
            raise RuntimeError("Python could not create the local virtual environment.")

    if query_scons_version(python_executable) != SCONS_VERSION:
        PIP_CACHE_DIRECTORY.mkdir(parents=True, exist_ok=True)
        environment = os.environ.copy()
        environment["PIP_CACHE_DIR"] = str(PIP_CACHE_DIRECTORY)
        print(f"Installing SCons {SCONS_VERSION} into the local virtual environment.", flush=True)
        completed = subprocess.run(
            [
                str(python_executable),
                "-m",
                "pip",
                "install",
                "--disable-pip-version-check",
                f"scons=={SCONS_VERSION}",
            ],
            cwd=GODOT_ROOT,
            env=environment,
            check=False,
        )
        if completed.returncode != 0:
            raise RuntimeError("SCons installation failed.")

    # Godot's SCons build compresses generated editor data with zstandard.
    if not has_python_module(python_executable, "zstandard"):
        PIP_CACHE_DIRECTORY.mkdir(parents=True, exist_ok=True)
        environment = os.environ.copy()
        environment["PIP_CACHE_DIR"] = str(PIP_CACHE_DIRECTORY)
        print("Installing zstandard into the local virtual environment.", flush=True)
        completed = subprocess.run(
            [
                str(python_executable),
                "-m",
                "pip",
                "install",
                "--disable-pip-version-check",
                "zstandard",
            ],
            cwd=GODOT_ROOT,
            env=environment,
            check=False,
        )
        if completed.returncode != 0:
            raise RuntimeError("zstandard installation failed.")

    return python_executable


ACCESSKIT_INSTALLER = GODOT_ROOT / "misc" / "scripts" / "install_accesskit.py"


def dependency_environment(extra_arguments: Sequence[str] = ()) -> dict[str, str]:
    environment = os.environ.copy()
    # Git Bash/MSYS2 set MSYSTEM, which makes Godot's Windows scripts use the
    # MinGW cross-compile layout (bin/build_deps) instead of
    # %LOCALAPPDATA%\Godot\build_deps. This helper builds with MSVC.
    if sys.platform == "win32" and not any(argument.startswith("use_mingw=") for argument in extra_arguments):
        environment.pop("MSYSTEM", None)
    return environment


def accesskit_folder() -> Path:
    local_app_data = os.getenv("LOCALAPPDATA")
    if sys.platform == "win32" and local_app_data:
        return Path(local_app_data) / "Godot" / "build_deps" / "accesskit"
    return GODOT_ROOT / "bin" / "build_deps" / "accesskit"


def required_accesskit_version() -> str | None:
    try:
        source = ACCESSKIT_INSTALLER.read_text(encoding="utf-8")
    except OSError:
        return None
    match = re.search(r'^ac_version = "([^"]+)"', source, re.MULTILINE)
    return match.group(1) if match else None


def installed_accesskit_version(folder: Path) -> str | None:
    # Godot's installer records the version since AccessKit 0.23.1; older
    # installations have no version file and are treated as outdated.
    try:
        return (folder / "version").read_text(encoding="utf-8").strip()
    except OSError:
        return None


def accesskit_managed_by_helper(extra_arguments: Sequence[str]) -> bool:
    for argument in extra_arguments:
        key, _, value = argument.partition("=")
        if key == "accesskit" and value.lower() in ("no", "false", "0", "off"):
            return False
        if key == "accesskit_sdk_path":
            return False
    return True


def ensure_accesskit(extra_arguments: Sequence[str]) -> None:
    """Install the AccessKit version Godot requires, as SCons silently disables it otherwise."""
    if not accesskit_managed_by_helper(extra_arguments):
        return
    required = required_accesskit_version()
    if required is None:
        return
    folder = accesskit_folder()
    installed = installed_accesskit_version(folder)
    if installed == required:
        return
    found = installed or ("an unversioned installation" if folder.exists() else "nothing")
    print(f"AccessKit {required} is required; found {found} in {folder}. Running {ACCESSKIT_INSTALLER.name}.", flush=True)
    completed = subprocess.run(
        [sys.executable, str(ACCESSKIT_INSTALLER)],
        cwd=GODOT_ROOT,
        env=dependency_environment(extra_arguments),
        check=False,
    )
    if completed.returncode != 0 or installed_accesskit_version(folder) != required:
        raise RuntimeError(
            f"AccessKit {required} installation failed. Retry, or build without screen reader support "
            "by passing `-- accesskit=no`."
        )


def choose(label: str, values: Sequence[str], current: str) -> str:
    print(f"\n{label}:")
    for index, value in enumerate(values, start=1):
        marker = " *" if value == current else ""
        print(f"  {index}. {value}{marker}")
    response = input("Selection (Enter keeps current): ").strip()
    if not response:
        return current
    try:
        selected_index = int(response) - 1
    except ValueError:
        print("Invalid selection; keeping the current value.")
        return current
    if selected_index < 0 or selected_index >= len(values):
        print("Invalid selection; keeping the current value.")
        return current
    return values[selected_index]


def choose_integer(label: str, current: int, minimum: int, maximum: int) -> int:
    response = input(f"{label} [{current}]: ").strip()
    if not response:
        return current
    try:
        value = int(response)
    except ValueError:
        print("Invalid number; keeping the current value.")
        return current
    if value < minimum or value > maximum:
        print(f"Value must be between {minimum} and {maximum}; keeping the current value.")
        return current
    return value


def is_valid_suffix(value: str) -> bool:
    return not value or re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*", value) is not None


def choose_suffix(current: str) -> str:
    response = input(f"Output suffix [{current or 'none'}] (Enter keeps current; clear removes suffix): ").strip()
    if not response:
        return current
    if response.lower() in ("none", "clear"):
        return ""
    if not is_valid_suffix(response):
        print("Suffixes may contain only ASCII letters, digits, underscores, and hyphens; keeping the current value.")
        return current
    return response


def display_settings(settings: BuildSettings, godot_platform: str) -> None:
    print("\nGodot desktop build settings")
    print(f"  Host platform:  {godot_platform}")
    print(f"  Architecture:   {settings.architecture}")
    if godot_platform == "windows":
        print(f"  Windows x86_64 exports: {settings.windows_exports} (HCSR {settings.player_hcsr})")
        print(f"  Android exports: {settings.android_exports}")
    else:
        linkage = f" (HCSR {settings.player_hcsr})" if godot_platform == "linuxbsd" else ""
        print(f"  Native export templates: {settings.unix_exports}{linkage}")
    print(f"  Target:         {settings.target}")
    print(f"  Mono:           {'included' if settings.mono else 'excluded'}")
    print(f"  HTML/CSS renderer: {settings.html_css_renderer}")
    if godot_platform == "windows":
        print(f"  ANGLE:          {'included' if settings.angle else 'excluded'}")
    print(f"  Developer build:{' yes' if settings.developer_build else ' no'}")
    print(f"  Output suffix:  {settings.suffix or 'none'}")
    print(f"  Parallel jobs:  {settings.jobs}")
    cache_limit = "unlimited" if settings.cache_limit_gib == 0 else f"{settings.cache_limit_gib} GiB"
    print(f"  SCons cache:    {cache_limit}")


def configure_interactively(settings: BuildSettings, godot_platform: str) -> BuildSettings | None:
    while True:
        display_settings(settings, godot_platform)
        print("\n  1. Change architecture")
        print("  2. Change target")
        print("  3. Toggle Mono")
        print("  4. Change HTML/CSS renderer")
        if godot_platform == "windows":
            print("  5. Toggle ANGLE")
        print("  6. Toggle developer build")
        print("  7. Change parallel jobs")
        print("  8. Change SCons cache limit")
        print("  9. Change output suffix")
        if godot_platform == "windows":
            print("  E. Embed Windows x86_64 exports")
            print("  H. Choose player HCSR linkage")
            print("  A. Embed Android APKs and Gradle source")
        else:
            print("  E. Build native export templates")
            if godot_platform == "linuxbsd":
                print("  H. Choose player HCSR linkage")
        print("  C. Clear output suffix")
        print("  R. Reset defaults")
        print("  B. Save and build")
        print("  Q. Quit")
        response = input("\nSelection [B]: ").strip().lower() or "b"
        if response == "1":
            settings.architecture = choose("Architecture", ARCHITECTURES, settings.architecture)
        elif response == "2":
            settings.target = choose("Target", TARGETS, settings.target)
        elif response == "3":
            settings.mono = not settings.mono
        elif response == "4":
            settings.html_css_renderer = choose(
                "HTML/CSS renderer",
                HTML_CSS_RENDERERS,
                settings.html_css_renderer,
            )
        elif response == "5":
            if godot_platform != "windows":
                print("ANGLE is available only for Windows builds.")
                continue
            settings.angle = not settings.angle
        elif response == "6":
            settings.developer_build = not settings.developer_build
        elif response == "7":
            settings.jobs = choose_integer("Parallel jobs", settings.jobs, 1, 256)
        elif response == "8":
            settings.cache_limit_gib = choose_integer(
                "Cache limit in GiB (0 is unlimited)", settings.cache_limit_gib, 0, 1024
            )
        elif response == "9":
            settings.suffix = choose_suffix(settings.suffix)
        elif response == "e" and godot_platform == "windows":
            settings.windows_exports = choose("Windows exports", ("none", "debug", "release", "both"), settings.windows_exports)
        elif response == "e":
            settings.unix_exports = choose("Native exports", ("none", "debug", "release", "both"), settings.unix_exports)
        elif response == "a" and godot_platform == "windows":
            settings.android_exports = choose("Android exports", tuple(ANDROID_EXPORTS), settings.android_exports)
        elif response == "h" and godot_platform in ("windows", "linuxbsd"):
            settings.player_hcsr = choose("Player HCSR", ("static", "dynamic"), settings.player_hcsr)
        elif response == "c":
            settings.suffix = ""
        elif response == "r":
            settings = default_settings()
        elif response == "b":
            return settings
        elif response == "q":
            return None
        else:
            print("Unknown selection.")


def validate_settings(settings: BuildSettings, godot_platform: str) -> None:
    if not is_valid_suffix(settings.suffix):
        raise RuntimeError("The output suffix may contain only ASCII letters, digits, underscores, and hyphens.")
    if settings.html_css_renderer in ("hcsr_newest", "hcsr_newest_dll") and not (
        _platform_helpers.newest_target_supported(settings.html_css_renderer, godot_platform, settings.architecture)
    ):
        raise RuntimeError(
            "hcsr_newest supports Windows x86_64 and Linux/macOS x86_64/ARM64. "
            "hcsr_newest_dll supports Windows x86_64 and Linux x86_64/ARM64."
        )
    if godot_platform == "macos" and settings.architecture == "x86_32":
        raise RuntimeError("Godot does not support x86_32 macOS builds.")


def build_command(
    settings: BuildSettings,
    godot_platform: str,
    clean: bool,
    extra_arguments: Sequence[str],
    generate_bundle: bool | None = None,
) -> list[str]:
    SCONS_CACHE_DIRECTORY.mkdir(parents=True, exist_ok=True)
    command = [
        sys.executable,
        "-m",
        "SCons",
        f"platform={godot_platform}",
        f"arch={settings.architecture}",
        f"target={settings.target}",
        f"module_mono_enabled={'yes' if settings.mono else 'no'}",
        f"module_html_css_renderer={settings.html_css_renderer}",
        f"dev_build={'yes' if settings.developer_build else 'no'}",
        f"cache_path={SCONS_CACHE_DIRECTORY}",
        f"cache_limit={settings.cache_limit_gib}",
        f"-j{settings.jobs}",
    ]
    command.append(f"extra_suffix={settings.suffix}")
    if clean:
        command.append("--clean")
    if godot_platform == "windows":
        command.extend((f"angle={'yes' if settings.angle else 'no'}", "d3d12=yes", "vulkan=yes"))
    if godot_platform == "macos" and settings.architecture == "arm64":
        command.append("metal=yes")
    command.extend(extra_arguments)
    if godot_platform == "macos" and settings.target == "editor":
        if generate_bundle is None:
            if not any(argument.startswith("generate_bundle=") for argument in extra_arguments):
                command.append("generate_bundle=yes")
        else:
            command.append(f"generate_bundle={'yes' if generate_bundle else 'no'}")
    return command


def format_command(command: Sequence[str]) -> str:
    if sys.platform == "win32":
        return subprocess.list2cmdline(command)
    return shlex.join(command)


def editor_binary_name(settings: BuildSettings, godot_platform: str) -> str:
    return (
        f"godot.{godot_platform}.editor"
        + (".dev" if settings.developer_build else "")
        + f".{settings.architecture}"
        + (f".{settings.suffix}" if settings.suffix else "")
        + (".mono" if settings.mono else "")
    )


def macos_app_path(settings: BuildSettings) -> Path:
    name = editor_binary_name(settings, "macos").replace(f".{settings.architecture}", "", 1)
    return GODOT_ROOT / "bin" / (name.replace(".", "_") + ".app")


def force_macos_hcsr_relink(settings: BuildSettings, godot_platform: str) -> None:
    if (
        godot_platform != "macos"
        or settings.target != "editor"
        or settings.html_css_renderer != "hcsr_newest"
    ):
        return

    runtime_identifier = "osx-arm64" if settings.architecture == "arm64" else "osx-x64"
    publish_directory = (
        GODOT_ROOT
        / "thirdparty"
        / "hcsr_newest"
        / "build"
        / "hcsr-bundle"
        / "static"
        / runtime_identifier
        / "Release"
    )
    hcsr_inputs = (
        publish_directory / "libhcsr_scene_combined.a",
        publish_directory / "hcsr_scene_initializer.o",
    )
    editor_binary = GODOT_ROOT / "bin" / editor_binary_name(settings, godot_platform)
    existing_inputs = [path for path in hcsr_inputs if path.is_file()]
    if not editor_binary.is_file() or not existing_inputs:
        return
    if max(path.stat().st_mtime_ns for path in existing_inputs) <= editor_binary.stat().st_mtime_ns:
        return

    print(
        f"HCSR static package is newer than the editor; forcing a fresh link: {editor_binary}",
        flush=True,
    )
    editor_binary.unlink()


def build_managed_editor_assemblies(settings: BuildSettings, godot_platform: str) -> None:
    if not settings.mono or settings.target != "editor":
        return

    binary_name = editor_binary_name(settings, godot_platform)
    if godot_platform == "windows":
        editor_candidates = (
            GODOT_ROOT / "bin" / (binary_name + ".console.exe"),
            GODOT_ROOT / "bin" / (binary_name + ".exe"),
        )
    else:
        # Use the executable just built, never a stale app bundle's executable.
        editor_candidates = (GODOT_ROOT / "bin" / binary_name,)

    editor_binary = next((path for path in editor_candidates if path.is_file()), None)
    if editor_binary is None:
        raise RuntimeError(
            "Godot Mono editor build did not produce any expected executable: "
            + ", ".join(str(path) for path in editor_candidates)
        )

    glue_directory = GODOT_ROOT / "modules" / "mono" / "glue"
    glue_command = [
        str(editor_binary),
        "--headless",
        "--generate-mono-glue",
        str(glue_directory),
    ]
    print(f"\nMono glue command: {format_command(glue_command)}\n", flush=True)
    completed = subprocess.run(glue_command, cwd=GODOT_ROOT, check=False)
    if completed.returncode != 0:
        raise RuntimeError("Godot Mono glue generation failed.")

    build_script = GODOT_ROOT / "modules" / "mono" / "build_scripts" / "build_assemblies.py"
    command = [
        sys.executable,
        str(build_script),
        "--godot-output-dir",
        str(GODOT_ROOT / "bin"),
        "--godot-platform",
        godot_platform,
    ]
    if settings.developer_build:
        command.append("--dev-debug")

    print(f"\nManaged assembly command: {format_command(command)}\n", flush=True)
    completed = subprocess.run(command, cwd=GODOT_ROOT, check=False)
    if completed.returncode != 0:
        raise RuntimeError("Godot managed assembly build failed.")

    required_assemblies = (
        GODOT_ROOT / "bin" / "GodotSharp" / "Api" / "Debug" / "GodotSharp.dll",
        GODOT_ROOT / "bin" / "GodotSharp" / "Api" / "Debug" / "GodotSharpEditor.dll",
        GODOT_ROOT / "bin" / "GodotSharp" / "Api" / "Release" / "GodotSharp.dll",
        GODOT_ROOT / "bin" / "GodotSharp" / "Api" / "Release" / "GodotSharpEditor.dll",
    )
    missing_assemblies = [str(path) for path in required_assemblies if not path.is_file()]
    if missing_assemblies:
        raise RuntimeError("Godot managed assembly build did not produce: " + ", ".join(missing_assemblies))


def parse_arguments() -> tuple[argparse.Namespace, list[str]]:
    parser = argparse.ArgumentParser(
        description="Configure and build Godot using a cached local Python/SCons environment.",
        epilog="Arguments after -- are forwarded verbatim to SCons.",
    )
    parser.add_argument(
        "--non-interactive",
        action="store_true",
        help="Build immediately using saved settings (or platform defaults).",
    )
    parser.add_argument("--reset-settings", action="store_true", help="Discard saved selections before configuring.")
    parser.add_argument(
        "--clean",
        action="store_true",
        help="Run SCons in clean mode using the selected configuration.",
    )
    parser.add_argument(
        "--print-command",
        action="store_true",
        help="Print the final SCons command without running it.",
    )
    parser.add_argument(
        "--suffix",
        help="Set or clear the persisted custom output suffix (for example, --suffix current or --suffix '').",
    )
    parser.add_argument(
        "--renderer",
        choices=HTML_CSS_RENDERERS,
        help="Select and persist the HTML/CSS renderer (new configurations default to hcsr_newest).",
    )
    parser.add_argument("--mono", action=argparse.BooleanOptionalAction, help="Enable or disable Mono for the editor")
    parser.add_argument("--android-exports", choices=tuple(ANDROID_EXPORTS))
    parser.add_argument("--unix-exports", choices=("none", "debug", "release", "both"))
    parser.add_argument("--runtime-output", type=Path, help="Also write reusable native runtime directories")
    parser.add_argument("--windows-exports", choices=("none", "debug", "release", "both"))
    parser.add_argument("--player-hcsr", choices=("static", "dynamic"))
    parser.add_argument("--embed-runtime", action="append", type=Path, default=[], help="Import a runtime receipt")
    arguments, extra_arguments = parser.parse_known_args()
    if extra_arguments and extra_arguments[0] == "--":
        extra_arguments = extra_arguments[1:]
    return arguments, extra_arguments


def run() -> int:
    if sys.version_info < (3, 9):
        raise RuntimeError("Python 3.9 or newer is required.")

    arguments, extra_arguments = parse_arguments()
    python_executable = bootstrap_virtual_environment()
    # A virtual environment's Python executable is commonly a symlink to the
    # base interpreter on POSIX hosts. Comparing resolved executable paths
    # therefore cannot tell whether this process is running inside the venv.
    if Path(sys.prefix).resolve() != VIRTUAL_ENVIRONMENT.resolve():
        sys.stdout.flush()
        completed = subprocess.run(
            [str(python_executable), str(Path(__file__).resolve()), *sys.argv[1:]],
            cwd=GODOT_ROOT,
            check=False,
        )
        return completed.returncode

    godot_platform = detect_godot_platform()
    if arguments.reset_settings and SETTINGS_PATH.exists():
        SETTINGS_PATH.unlink()
    settings = load_settings()
    if arguments.renderer is not None:
        settings.html_css_renderer = arguments.renderer
    if arguments.mono is not None:
        settings.mono = arguments.mono
    if arguments.android_exports:
        settings.android_exports = arguments.android_exports
    if arguments.unix_exports:
        settings.unix_exports = arguments.unix_exports
    if arguments.windows_exports:
        settings.windows_exports = arguments.windows_exports
    if arguments.player_hcsr:
        settings.player_hcsr = arguments.player_hcsr
    if arguments.suffix is not None:
        settings.suffix = arguments.suffix

    if not arguments.non_interactive and sys.stdin.isatty():
        configured_settings = configure_interactively(settings, godot_platform)
        if configured_settings is None:
            return 0
        settings = configured_settings
    else:
        display_settings(settings, godot_platform)

    validate_settings(settings, godot_platform)
    # A macOS Mono bundle copies bin/GodotSharp, which can only be built after
    # the native editor exists and has generated the managed API glue.
    staged_macos_mono_bundle = (
        godot_platform == "macos" and settings.target == "editor" and settings.mono and not arguments.clean
    )
    command = build_command(
        settings,
        godot_platform,
        arguments.clean,
        extra_arguments,
        generate_bundle=False if staged_macos_mono_bundle else None,
    )
    print(f"\nGodot root: {GODOT_ROOT}")
    print(f"Build command: {format_command(command)}\n")
    embed = settings.target == "editor" and not arguments.clean and (
        settings.windows_exports != "none" or arguments.embed_runtime
        or settings.android_exports != "none" or settings.unix_exports != "none"
    )
    players = []
    unix_modes = ()
    native_commands = []
    android_architectures = ANDROID_EXPORTS[settings.android_exports] if embed else ()
    android_environment = None
    dynamic = settings.player_hcsr == "dynamic"
    player_suffix = "player_dynamic" if dynamic else "player"
    player_renderer = "hcsr_newest_dll" if dynamic else "hcsr_newest"
    if embed:
        if settings.mono or settings.html_css_renderer != "hcsr_newest":
            raise RuntimeError("Portable builds require a native editor with static HCSR. Disable Mono in the build menu.")
        revisions = embedded_exports.identity(GODOT_ROOT)
        changes = embedded_exports.uncommitted(GODOT_ROOT)
        if changes:
            print(f"WARNING: {len(changes)} uncommitted changes. The runtimes will still be labelled {revisions['engine'][:10]}.")
        if settings.windows_exports != "none":
            if godot_platform != "windows" or settings.architecture != "x86_64":
                raise RuntimeError("Build Windows players on Windows x86_64 or import a matching receipt.")
            modes = embedded_exports.MODES if settings.windows_exports == "both" else (settings.windows_exports,)
            for mode in modes:
                player = replace(settings, target="template_" + mode, developer_build=False,
                                 suffix=player_suffix, html_css_renderer=player_renderer)
                args = build_command(player, godot_platform, False, [
                    *extra_arguments, "library_type=shared_library", "windows_player=yes"
                ])
                print("Player command:", format_command(args))
                players.append((mode, args))
        if settings.unix_exports != "none":
            if godot_platform not in ("linuxbsd", "macos"):
                raise RuntimeError("Build Unix exports on the target OS and import the receipt with --embed-runtime.")
            unix_modes = embedded_exports.MODES if settings.unix_exports == "both" else (settings.unix_exports,)
            for mode in unix_modes:
                # HCSR is always static on macOS.
                linux = godot_platform == "linuxbsd"
                player = replace(settings, target="template_" + mode, developer_build=False,
                                 suffix=player_suffix if linux else "player",
                                 html_css_renderer=player_renderer if linux else "hcsr_newest")
                native_commands.append((godot_platform, build_command(player, godot_platform, False, extra_arguments)))
        if android_architectures:
            if godot_platform != "windows":
                raise RuntimeError("Android HCSR builds require the Windows NDK toolchain.")
            android_environment, tools = android_toolchain.environment(
                GODOT_ROOT, dependency_environment(extra_arguments))
            print("Android toolchain:", tools)
            for mode in embedded_exports.MODES:
                for architecture in android_architectures:
                    player = replace(settings, target="template_" + mode, developer_build=False, suffix="",
                                     architecture=architecture)
                    native_commands.append(("android", build_command(
                        player, "android", False, ["swappy=no", "generate_android_binaries=no"])))
        for _, args in native_commands:
            print("Template command:", format_command(args))
    if arguments.print_command:
        return 0
    save_settings(settings)

    if not arguments.clean:
        ensure_accesskit(extra_arguments)
    # Every SCons run rewrites the module list, so describe each target right after building it.
    build_metadata = {}
    for target_platform, args in [("windows", args) for _, args in players] + native_commands:
        result = subprocess.run(args, cwd=GODOT_ROOT, env=android_environment if target_platform == "android"
                                else dependency_environment(extra_arguments))
        if result.returncode:
            return result.returncode
        described = embedded_exports.build_metadata(GODOT_ROOT, args)
        mode = next(argument for argument in args if argument.startswith("target="))[len("target=template_"):]
        if target_platform in ("android", "macos"):
            # These packages hold several builds. Report what all of them provide.
            mode = "all"
            described.pop("build_options")
            previous = build_metadata.get((target_platform, mode))
            if previous:
                described["modules"] = sorted(set(previous["modules"]) & set(described["modules"]))
        build_metadata[target_platform, mode] = described
    if android_architectures:
        java = GODOT_ROOT / "platform/android/java"
        abis = ",".join(android_toolchain.ABIS[architecture] for architecture in android_architectures)
        result = subprocess.run([str(java / "gradlew.bat"), "generateGodotTemplates", "--no-daemon",
                                 "-PtemplateAbis=" + abis], cwd=java, env=android_environment)
        if result.returncode:
            return result.returncode
    sys.stdout.flush()
    force_macos_hcsr_relink(settings, godot_platform)
    completed = subprocess.run(command, cwd=GODOT_ROOT, env=dependency_environment(extra_arguments), check=False)
    if completed.returncode != 0 or arguments.clean:
        return completed.returncode

    build_managed_editor_assemblies(settings, godot_platform)
    if staged_macos_mono_bundle:
        bundle_command = build_command(
            settings,
            godot_platform,
            False,
            extra_arguments,
            generate_bundle=True,
        )
        print(f"\nBundle command: {format_command(bundle_command)}\n", flush=True)
        completed = subprocess.run(bundle_command, cwd=GODOT_ROOT, check=False)
        if completed.returncode != 0:
            return completed.returncode
    if embed:
        if revisions != embedded_exports.identity(GODOT_ROOT):
            raise RuntimeError("Source revisions changed during build. Run again.")
        bundles = [embedded_exports.windows_bundle(GODOT_ROOT, mode, settings.player_hcsr, settings.angle)
                   for mode, _ in players]
        if unix_modes:
            linkage = settings.player_hcsr if godot_platform == "linuxbsd" else "static"
            bundles.extend(embedded_exports.unix_bundles(GODOT_ROOT, godot_platform, settings.architecture, unix_modes, linkage))
        if android_architectures:
            bundles.extend(embedded_exports.android_bundles(GODOT_ROOT, android_architectures))
        for _, _, metadata in bundles:
            target_platform = "linuxbsd" if metadata["platform"] == "linux" else metadata["platform"]
            mode = "all" if target_platform in ("android", "macos") else metadata["configuration"]
            metadata.update(build_metadata[target_platform, mode])
        if arguments.runtime_output:
            for bundle in bundles:
                embedded_exports.write_receipt(arguments.runtime_output, revisions, bundle)
        bundles.extend(embedded_exports.imported_bundle(path, revisions) for path in arguments.embed_runtime)
        bundles = embedded_exports.merge_macos(bundles, GODOT_ROOT / "bin/macos.universal.player.zip")
        if godot_platform == "macos":
            identity = next((argument.partition("=")[2] for argument in extra_arguments
                             if argument.startswith("bundle_sign_identity=")), "") or "-"
            embedded_exports.pack_app(macos_app_path(settings), revisions, bundles, identity)
            return 0
        stem = GODOT_ROOT / "bin" / editor_binary_name(settings, godot_platform)
        extension = ".exe" if godot_platform == "windows" else ""
        embedded_exports.pack(Path(str(stem) + extension), revisions, bundles)
    return 0


def main() -> int:
    try:
        return run()
    except (OSError, RuntimeError) as error:
        print(f"Build setup failed: {error}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nBuild cancelled.", file=sys.stderr)
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
