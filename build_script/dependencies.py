"""Downloads what the build needs into one folder. Nothing is installed on the system."""

from __future__ import annotations

import hashlib
import importlib.util
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import urllib.error
import urllib.request
import zipfile
from http.client import HTTPException
from pathlib import Path
from typing import NamedTuple

GODOT_ROOT = Path(__file__).resolve().parent.parent
ROOT = Path(os.environ.get("GODOT_BUILD_DEPS") or GODOT_ROOT / "build_script/.deps").resolve()

# Windows translates its errors, and a console can't always show them.
for stream in (sys.stdout, sys.stderr):
    if hasattr(stream, "reconfigure"):
        stream.reconfigure(errors="replace")

# From SConstruct.
MINIMUM_PYTHON = (3, 10)


class Package(NamedTuple):
    folder: str
    url: str
    # SHA-256, or SHA-512 where that is what the publisher lists.
    digest: str
    # The part of the archive to keep. It becomes the folder.
    subfolder: str = ""


GITHUB = "https://github.com/godotengine"
NUGET = "https://www.nuget.org/api/v2/package"
RUST = "https://static.rust-lang.org/dist/2026-12-24/llvm-tools-1.101.0"
DOTNET = "https://builds.dotnet.microsoft.com/dotnet/Sdk/10.0.405/dotnet-sdk-10.0.405"

# The versions of what Godot has installers for must match those in misc/scripts.
ACCESSKIT = Package("accesskit", f"{GITHUB}/godot-accesskit-c-static/releases/download/0.23.1/accesskit-c-0.23.1.zip",
                    "b9b42ccf2443c880afdb69057347c0d359e10865e29c35bff92ef7a4981ec3f7", "accesskit-c-0.23.1")
PIX = Package("pix", f"{NUGET}/WinPixEventRuntime/1.0.240308001",
              "726acc93d6968e2146261a1e415521747d50ad69894c2b42b5d0d4c29fd66ec4")
AGILITY = Package("agility_sdk", f"{NUGET}/Microsoft.Direct3D.D3D12/1.618.5",
                  "0027fc24f947c48dbded13ada7d280be221eb651644e23a8a476f0f1f0a079dd")
MESA = {
    arch: Package(f"mesa-{arch}-msvc",
                  f"{GITHUB}/godot-nir-static/releases/download/25.3.1-3/godot-nir-static-{arch}-msvc-release.zip", digest)
    for arch, digest in {
        "x86_64": "f7796c97657fab348774906dc938bb46fbfd1e45434244141fc8886e5e4b5530",
        "x86_32": "f629b7a27e2bd3f67048ff234d189059240848e8d016bd5c5fd0b48de4059126",
        "arm64": "75fe3827ec704b21011c380865ed0875077d7c31dfa6e4e2ffcf40709d073f6a",
    }.items()
}
ANGLE = {
    name: Package(f"angle-{name}", f"{GITHUB}/godot-angle-static/releases/download/chromium%2F8118.1/godot-angle-static-{name}-release.zip", digest)
    for name, digest in {
        "x86_64-msvc": "8c837f3d583dbf699da857d86ae821b3759524f0e646eb6f9528ff5a09347993",
        "x86_32-msvc": "4aa22dec702e307aa3a23beee70ac7a37af5d10cc0e4e2c95f8f42c78681737a",
        "arm64-msvc": "9e15d174d287f4d96b72b4081e64e7220f52b484a3853ed0382020c48c214f6d",
        "x86_64-macos": "63fb4c8e9afdfe7a1be005540f0f8d24c34ce684b78a4e0adcc60320a78fea0a",
        "arm64-macos": "e04ab7af05995749ec66f363a720ec72071ff85df6996a36127a4770962ceb6a",
    }.items()
}
MOLTENVK = Package("moltenvk", "https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos.tar",
                   "f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e", "MoltenVK/MoltenVK/static/MoltenVK.xcframework")
DOTNET_SDK = {
    ("windows", "x86_64"): Package("dotnet", DOTNET + "-win-x64.zip", "0f6f74b00a3a610520f722ae54ef00fdd5039df797eae23f42ed705a0d7d156759ca4aedbf888f5039d60d75e9a547e330e03e3f73a567a06c519fb09237c282"),
    ("windows", "arm64"): Package("dotnet", DOTNET + "-win-arm64.zip", "a96be4113967276934d3824b673339ed64eb1ec5420b101540453b7d47a235597885541de1cd0aba92d6b7ddb287d98681dbc9fa017cf431a66ec7dd20e6b8be"),
    ("linuxbsd", "x86_64"): Package("dotnet", DOTNET + "-linux-x64.tar.gz", "04194d97c08e371b9a91fa0617ad23dc6b228d3f7c776201c01af1433d569f95f3f30c88c6617c3bbc70f54eb8b4c4333a8b02bdb3ec80fb684dce54e2a37da5"),
    ("linuxbsd", "arm64"): Package("dotnet", DOTNET + "-linux-arm64.tar.gz", "edd11c67120c01ca567547f5eaf018fbff6dad7f3bf09b2528b81f4e52c99aec931be3a486552578b988937ef3fabf7a097e9d9fdc91473c79503ae3cee8d7bb"),
    ("macos", "x86_64"): Package("dotnet", DOTNET + "-osx-x64.tar.gz", "7bfabbb3225bf94932bbc22e2bd736b4198c4411845de25e0f20c890acc018d3748932e243110a378d328e4fef46869e484d74078b180fbf596f5ded22db77e5"),
    ("macos", "arm64"): Package("dotnet", DOTNET + "-osx-arm64.tar.gz", "4930fde3d05c805ea811953d18fdad639dc5b06d865a24a5cbfa19552ec136b5cd30795d73c9cac5df4ec7e3f8c9236df154d2edb3ee3adbee0156f674cf4543"),
}
# The one that Apple provides is older than what Godot's build needs.
PYTHON = {
    ("macos", architecture): Package("python", "https://github.com/astral-sh/python-build-standalone/releases/download/20261215/"
                                     f"cpython-3.13.18%2B20261215-{target}-install_only_stripped.tar.gz", digest, "python")
    for architecture, target, digest in (
        ("x86_64", "x86_64-apple-darwin", "f42a1c210e73a27dcbecb5bafc0ef6733b5d9f2606c73fc714ecef3e3428cfc0"),
        ("arm64", "aarch64-apple-darwin", "d48c41b0e03bb060c3a87e18b00e4b1947671fb0286fa6c9066e1637f40c82c8"),
    )
}
# LLVM itself is a download of a gigabyte. Rust publishes only its command line tools.
LLVM = {
    key: Package("llvm", f"{RUST}-{target}.tar.xz", digest, f"llvm-tools-1.101.0-{target}/llvm-tools-preview/lib/rustlib/{target}")
    for key, target, digest in (
        (("windows", "x86_64"), "x86_64-pc-windows-msvc", "0b946816f514d6d9b1d8beb3605789d4454f7dc6c7e817a670aa30ce7c013bca"),
        (("windows", "arm64"), "aarch64-pc-windows-msvc", "a66b30ba94cce6933c0fc6aca5e830cd480044da6398feb4e20c94e53124ec87"),
        (("macos", "x86_64"), "x86_64-apple-darwin", "d4aa12da83991bab960e9f9b0f7eb32291ad4e35e886636b11759680f751c307"),
        (("macos", "arm64"), "aarch64-apple-darwin", "eefa29c768842aa2f5276cd81eab1d6406f92e500a31b3f8016be0c092f6ef7e"),
    )
}


def long_path(path: Path) -> str:
    # The .NET SDK has names that exceed the usual limit of Windows in a deep checkout.
    return "\\\\?\\" + str(path.resolve()) if sys.platform == "win32" else str(path)


ATTEMPTS = 5


def download(url: str, digest: str, target: Path) -> None:
    """Only a file with the right digest gets the target's name."""
    algorithm = "sha512" if len(digest) == 128 else "sha256"
    target.parent.mkdir(parents=True, exist_ok=True)
    print("Downloading", url, flush=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as folder:
        partial = Path(folder) / "download"
        partial.touch()
        for attempt in range(1, ATTEMPTS + 1):
            try:
                fetch(url, partial)
                break
            except (OSError, HTTPException) as error:
                if "CERTIFICATE_VERIFY_FAILED" in str(error) and sys.platform == "darwin":
                    raise RuntimeError("This Python has no certificates. Run its 'Install Certificates.command', "
                                       "or use /usr/bin/python3.") from error
                refused = isinstance(error, urllib.error.HTTPError) and error.code < 500
                if attempt == ATTEMPTS or refused:
                    raise RuntimeError(f"Can't download {url}: {error}") from error
                print(f"The connection was lost ({error}). Trying again: {url}", flush=True)
                time.sleep(attempt)
        found = hashlib.new(algorithm, partial.read_bytes()).hexdigest()
        if found != digest:
            raise RuntimeError(f"{url} isn't the expected file. Its {algorithm} is {found}.")
        os.replace(partial, target)


def fetch(url: str, partial: Path) -> None:
    """Continue after what the file already has."""
    start = partial.stat().st_size
    request = urllib.request.Request(url, headers={"Range": f"bytes={start}-"} if start else {})
    with urllib.request.urlopen(request, timeout=60) as response:
        resumed = start and response.status == 206
        expected = response.headers.get("Content-Length")
        received = 0
        with partial.open("ab" if resumed else "wb") as stream:
            while data := response.read(1 << 20):
                stream.write(data)
                received += len(data)
    # A connection that closes early looks like the end of the file.
    if expected and received < int(expected):
        raise OSError(f"received {received} of {expected} bytes")


def extract(archive: Path, folder: Path) -> None:
    if zipfile.is_zipfile(archive):
        with zipfile.ZipFile(archive) as source:
            source.extractall(long_path(folder))
    else:
        with tarfile.open(archive) as source:
            options = {"filter": "tar"} if hasattr(tarfile, "tar_filter") else {}
            source.extractall(long_path(folder), **options)


def install(package: Package) -> Path:
    folder = ROOT / package.folder
    stamp = folder / ".installed"
    if stamp.is_file() and stamp.read_text(encoding="utf-8") == package.digest:
        return folder
    ROOT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT, prefix="new-", **({"ignore_cleanup_errors": True} if sys.version_info >= (3, 10) else {})) as temporary:
        archive = Path(temporary) / "archive"
        contents = Path(temporary) / "x"
        download(package.url, package.digest, archive)
        extract(archive, contents)
        contents /= package.subfolder
        if not contents.is_dir():
            raise RuntimeError(f"{package.url} has no {package.subfolder}")
        if package is ACCESSKIT:
            # Checked by Godot's build.
            (contents / "version").write_text(package.subfolder.rpartition("-")[2], encoding="utf-8")
        if package.folder == "llvm":
            # The archiver and the librarian are the same program.
            for name in ("llvm-ar.exe", "llvm-lib.exe") if sys.platform == "win32" else ():
                if not (contents / "bin" / name).is_file():
                    shutil.copy2(contents / "bin/llvm-ar.exe", contents / "bin" / name)
        (contents / ".installed").write_text(package.digest, encoding="utf-8")
        if folder.exists():
            shutil.rmtree(long_path(folder))
        os.replace(long_path(contents), long_path(folder))
    return folder


def required(platform: str, architecture: str, html_renderer: bool, mono: bool, angle: bool, arguments: list[str]) -> list[Package]:
    given = dict(argument.partition("=")[::2] for argument in arguments)

    def enabled(option):
        return given.get(option, "yes").lower() not in ("no", "false", "0", "off")

    packages = []
    if enabled("accesskit") and "accesskit_sdk_path" not in given:
        packages.append(ACCESSKIT)
    if platform == "windows" and "use_mingw" not in given:
        if enabled("d3d12") and architecture in MESA:
            packages += [package for option, package in (("pix_path", PIX), ("agility_sdk_path", AGILITY), ("mesa_libs", MESA[architecture]))
                         if option not in given]
        if angle and "angle_libs" not in given and f"{architecture}-msvc" in ANGLE:
            packages.append(ANGLE[f"{architecture}-msvc"])
    if platform == "macos":
        if enabled("vulkan") and "vulkan_sdk_path" not in given and not enabled_volk(given):
            packages.append(MOLTENVK)
        if enabled("angle") and "angle_libs" not in given:
            packages.append(ANGLE[f"{architecture}-macos"])
    # These run here, so they are for this computer and not for the target.
    host = (platform, host_architecture())
    if html_renderer or mono:
        packages.append(DOTNET_SDK[host])
    if html_renderer and host in LLVM:
        packages.append(LLVM[host])
    return packages


def enabled_volk(given: dict[str, str]) -> bool:
    return given.get("use_volk", "no").lower() in ("yes", "true", "1", "on")


def host_architecture() -> str:
    import platform

    return "arm64" if platform.machine().lower() in ("arm64", "aarch64") else "x86_64"


def scons_arguments(packages: list[Package]) -> list[str]:
    options = {"accesskit": "accesskit_sdk_path", "pix": "pix_path", "agility_sdk": "agility_sdk_path",
               "moltenvk": "vulkan_sdk_path", "mesa": "mesa_libs", "angle": "angle_libs"}
    result = []
    for package in packages:
        # Godot adds the architecture to the paths of Mesa and ANGLE.
        name = package.folder.partition("-")[0]
        if name in options:
            result.append(f"{options[name]}={ROOT / name}")
    return result


def build_python(platform: str, version: tuple = tuple(sys.version_info[:2])) -> str:
    """The Python for the virtual environment."""
    if version >= MINIMUM_PYTHON:
        return sys.executable
    package = PYTHON.get((platform, host_architecture()))
    if package is None:
        raise RuntimeError("Python {}.{} or newer is required.".format(*MINIMUM_PYTHON))
    return str(install(package) / "bin/python3")


def ensure_html_renderer() -> None:
    folder = GODOT_ROOT / "thirdparty/hcsr_newest"
    if (folder / "tools").is_dir():
        return
    print("Fetching the HTML renderer submodule.", flush=True)
    if subprocess.run(["git", "submodule", "update", "--init", "--recursive", "thirdparty/hcsr_newest"], cwd=GODOT_ROOT).returncode:
        raise RuntimeError("Can't fetch thirdparty/hcsr_newest. Check that you have access to its repository, "
                           "or build with --renderer none.")


def environment(base: dict[str, str]) -> dict[str, str]:
    """What the build finds before anything that is installed on the system."""
    result = dict(base)
    # Python, SCons and CMake.
    folders = [Path(sys.prefix) / ("Scripts" if sys.platform == "win32" else "bin")]
    if (ROOT / "dotnet").is_dir():
        folders.append(ROOT / "dotnet")
        result.update(DOTNET_ROOT=str(ROOT / "dotnet"), DOTNET_CLI_HOME=str(ROOT / "dotnet-home"),
                      DOTNET_CLI_TELEMETRY_OPTOUT="1", DOTNET_NOLOGO="1", DOTNET_GENERATE_ASPNET_CERTIFICATE="false",
                      DOTNET_ADD_GLOBAL_TOOLS_TO_PATH="false")
        if sys.platform.startswith("linux"):
            # Otherwise it needs ICU.
            result["DOTNET_SYSTEM_GLOBALIZATION_INVARIANT"] = "1"
        # On Windows, the script of the HTML renderer expects the packages in the folder of the user.
        result["NUGET_PACKAGES"] = str(Path(result.get("USERPROFILE", ROOT)) / ".nuget/packages" if sys.platform == "win32"
                                       else ROOT / "nuget")
    if (ROOT / "llvm").is_dir():
        folders.append(ROOT / "llvm/bin")
    if sys.platform == "win32":
        # .NET looks for the linker with vswhere, and expects it here.
        installer = visual_studio_installer()
        if installer.is_dir():
            folders.append(installer)
    result["PATH"] = os.pathsep.join([*map(str, folders), result.get("PATH", "")])
    return result


def visual_studio_installer() -> Path:
    return Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / "Microsoft Visual Studio/Installer"


def compiler_environment(base: dict[str, str]) -> dict[str, str]:
    """The environment of an x64 Visual Studio prompt."""
    vswhere = visual_studio_installer() / "vswhere.exe"
    found = ""
    if vswhere.is_file():
        found = subprocess.run([str(vswhere), "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                "-property", "installationPath"], capture_output=True, text=True).stdout.strip()
    script = Path(found) / "VC/Auxiliary/Build/vcvars64.bat"
    if not found or not script.is_file():
        raise RuntimeError("Install Visual Studio or its Build Tools, with 'Desktop development with C++'.")
    output = subprocess.run(f'call "{script}" >nul && set', shell=True, env=base, capture_output=True, text=True, errors="replace").stdout
    result = dict(line.split("=", 1) for line in output.splitlines() if "=" in line[1:])
    if not shutil.which("cl", path=result.get("PATH") or result.get("Path", "")):
        raise RuntimeError(f"{script} didn't provide a compiler.")
    return result


# Command, and its package for apt, dnf and pacman.
LINUX_TOOLS = (
    ("g++", ("build-essential", "gcc-c++", "gcc")),
    ("make", ("build-essential", "make", "make")),
    ("pkg-config", ("pkg-config", "pkgconf-pkg-config", "pkgconf")),
    ("wayland-scanner", ("libwayland-bin", "wayland-devel", "wayland")),
)
ZLIB = ("zlib1g-dev", "zlib-devel", "zlib")


def check_linux_packages(html_renderer: bool, has_environment: bool) -> None:
    """Compilers and system headers need administrator rights, so only say how to install them."""
    missing = [packages for tool, packages in LINUX_TOOLS if not shutil.which(tool)]
    if html_renderer and shutil.which("g++") and subprocess.run(
            ["g++", "-E", "-x", "c++", "-include", "zlib.h", "/dev/null"], capture_output=True).returncode:
        missing.append(ZLIB)
    elif html_renderer and not shutil.which("g++"):
        missing.append(ZLIB)
    # Debian and Ubuntu leave this out of Python.
    if not has_environment and importlib.util.find_spec("ensurepip") is None:
        missing.append(("python3-venv", "python3", "python"))
    if not missing:
        return
    managers = (("apt-get", "sudo apt-get install"), ("dnf", "sudo dnf install"), ("pacman", "sudo pacman -S"))
    index, command = next(((i, text) for i, (name, text) in enumerate(managers) if shutil.which(name)), (0, managers[0][1]))
    raise RuntimeError("Some system packages are missing. Install them with:\n    " + command + " "
                       + " ".join(dict.fromkeys(packages[index] for packages in missing)))


def version_in_script(script: str, variable: str) -> str:
    source = (GODOT_ROOT / "misc/scripts" / script).read_text(encoding="utf-8")
    return re.search(rf'^{variable} = "([^"]+)"', source, re.MULTILINE).group(1)
