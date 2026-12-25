"""Append export runtimes to the editor. File offsets are relative to the start of the editor."""
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import zlib
import zipfile

from android_toolchain import ABIS

MAGIC = b"GDEXP001"
FOOTER = struct.Struct("<I8s")
TEMPLATE = re.compile(r"windows_(debug|release)_(x86_64|arm64|x86_32)\.exe|linux_(debug|release)\.(x86_64|arm64|x86_32)|macos\.zip|android_(debug\.apk|release\.apk|source\.zip)|web_\w+\.zip|"
                      r"godot_\w+_vk\.dll|libgodot_\w+_vk\.so")
MODES = ("debug", "release")
OPTIONAL_METADATA = ("upscaler", "precision", "modules", "build_options")
# These say where a dependency is on this computer.
DEPENDENCY_OPTIONS = ("accesskit_sdk_path=", "pix_path=", "agility_sdk_path=", "vulkan_sdk_path=", "mesa_libs=", "angle_libs=")
HCSR_DLLS = ("hcsr_scene.dll", "hcsr_render_d3d12.dll", "hcsr_render_vulkan.dll")


def identity(root):
    def revision(directory):
        return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=directory, text=True).strip()

    return {"engine": revision(root), "hcsr": revision(root / "thirdparty/hcsr_newest"),
            "cgd_abi": 4}


def uncommitted(root):
    """Tracked changes that the recorded revisions do not describe."""
    changes = subprocess.check_output(["git", "status", "--porcelain", "--untracked-files=no"], cwd=root, text=True)
    return [line[3:] for line in changes.splitlines()]


def build_metadata(root, command):
    """Describe the build that just finished. The module header always belongs to the latest one."""
    header = (root / "modules/modules_enabled.gen.h").read_text(encoding="utf-8")
    local = ("cache_path=", "cache_limit=", "extra_suffix=", "ANDROID_HOME=", "-j", *DEPENDENCY_OPTIONS)
    options = sorted(argument for argument in command[3:] if not argument.startswith(local))
    double = "precision=double" in options
    return {"precision": "double" if double else "single", "build_options": options,
            "modules": sorted(name.lower() for name in re.findall(r"#define MODULE_(\w+)_ENABLED", header))}


def write_receipt(folder, revisions, bundle):
    """Produce a relocatable runtime directory for another editor host."""
    name, files, metadata = bundle
    folder = folder / name
    folder.mkdir(parents=True, exist_ok=True)
    hashes = {}
    for filename, source in files.items():
        target = folder / filename
        shutil.copy2(source, target)
        hashes[filename] = hashlib.sha256(target.read_bytes()).hexdigest()
    receipt = folder / "runtime.json"
    receipt.write_text(json.dumps(dict(metadata, **revisions, template=name, files=hashes), indent=2), encoding="utf-8")
    print("Runtime receipt:", receipt)


def unix_bundles(root, platform, architecture, modes, linkage):
    output = root / "bin"
    if platform == "macos":
        # The macOS exporter selects the binary from a single app skeleton.
        skeleton = root / "misc/dist/macos_template.app"
        package = output / f"macos.{architecture}.player.zip"
        with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED) as archive:
            for path in sorted(skeleton.rglob("*")):
                if path.is_file() and path.name != ".gitignore":
                    archive.write(path, path.relative_to(skeleton.parent))
            for mode in modes:
                archive.write(output / f"godot.macos.template_{mode}.{architecture}.player",
                              f"{MACOS_BINARIES}godot_macos_{mode}.{architecture}")
        yield "macos.zip", {"macos.zip": package}, dict(platform=platform, architecture=architecture,
            configuration="both" if len(modes) == 2 else modes[0], hcsr_linkage=linkage, dependencies=[])
        return
    suffix = "player_dynamic" if linkage == "dynamic" else "player"
    for mode in modes:
        name = f"linux_{mode}.{architecture}"
        files = {name: output / f"godot.linuxbsd.template_{mode}.{architecture}.{suffix}"}
        if linkage == "dynamic":
            for lib in ("libhcsr_scene.so", "libhcsr_render_vulkan.so", "libhcsr_native_codecs.so"):
                files[lib] = output / lib
        # The Linux exporter already copies shared HCSR libraries from the template directory.
        yield name, files, dict(platform="linux", architecture=architecture, configuration=mode,
                                hcsr_linkage=linkage, dependencies=[])


MACOS_BINARIES = "macos_template.app/Contents/MacOS/"
MACHO_ALIGNMENT = 14


def universal_binary(images):
    """Join thin 64-bit Mach-O images, as lipo does, so any host can assemble a universal template."""
    header = struct.pack(">II", 0xcafebabe, len(images))
    offset = 1 << MACHO_ALIGNMENT
    body = b""
    for image in images:
        magic, cpu, subtype = struct.unpack_from("<III", image)
        if magic != 0xfeedfacf:
            raise RuntimeError("Expected a thin 64-bit Mach-O image.")
        header += struct.pack(">IIIII", cpu, subtype, offset, len(image), MACHO_ALIGNMENT)
        padding = -len(image) % (1 << MACHO_ALIGNMENT)
        body += image + b"\0" * padding
        offset += len(image) + padding
    return header.ljust(1 << MACHO_ALIGNMENT, b"\0") + body


def merge_macos(bundles, destination):
    """The editor holds one macos.zip. Combine receipts from Intel and Apple silicon hosts."""
    bundles = list(bundles)
    macos = [bundle for bundle in bundles if bundle[0] == "macos.zip"]
    if len(macos) < 2:
        return bundles
    metadata = [bundle[2] for bundle in macos]
    if sorted(data["architecture"] for data in metadata) != ["arm64", "x86_64"]:
        raise RuntimeError("Import at most one macOS runtime for each of arm64 and x86_64.")
    if any(metadata[0].get(key) != metadata[1].get(key) for key in ("configuration", "hcsr_linkage", "precision")):
        raise RuntimeError("The macOS runtimes were built with different configurations.")
    modes = MODES if metadata[0]["configuration"] == "both" else (metadata[0]["configuration"],)
    archives = {data["architecture"]: zipfile.ZipFile(bundle[1]["macos.zip"]) for bundle, data in zip(macos, metadata)}
    try:
        with zipfile.ZipFile(destination, "w", zipfile.ZIP_DEFLATED) as output:
            source = archives["arm64"]
            for name in source.namelist():
                if not name.startswith(MACOS_BINARIES):
                    output.writestr(name, source.read(name))
            for mode in modes:
                images = [archives[arch].read(f"{MACOS_BINARIES}godot_macos_{mode}.{arch}") for arch in ("x86_64", "arm64")]
                output.writestr(f"{MACOS_BINARIES}godot_macos_{mode}.universal", universal_binary(images))
    finally:
        for archive in archives.values():
            archive.close()
    merged = dict(metadata[0], architecture="arm64,x86_64")
    if all("modules" in data for data in metadata):
        merged["modules"] = sorted(set(metadata[0]["modules"]) & set(metadata[1]["modules"]))
    merged.pop("build_options", None)
    return [bundle for bundle in bundles if bundle[0] != "macos.zip"] + [("macos.zip", {"macos.zip": destination}, merged)]


def android_abis(archive, prefix):
    return {path.split("/")[1] for path in archive.namelist()
            if path.startswith(prefix) and path.endswith("/libgodot_android.so")}


def android_bundles(root, architectures):
    expected = {ABIS[architecture] for architecture in architectures}
    for mode in (*MODES, "source"):
        name = "android_source.zip" if mode == "source" else f"android_{mode}.apk"
        package = root / "bin" / name
        found = {}
        with zipfile.ZipFile(package) as archive:
            if mode == "source":
                for variant in MODES:
                    path = f"libs/{variant}/godot-lib.template_{variant}.aar"
                    if path not in archive.namelist():
                        raise RuntimeError(f"Missing {variant} AAR in {package}")
                    with zipfile.ZipFile(io.BytesIO(archive.read(path))) as library:
                        found[path] = android_abis(library, "jni/")
            else:
                found[name] = android_abis(archive, "lib/")
        for source, abis in found.items():
            # An extra ABI is an engine left over from an older build.
            if abis != expected:
                raise RuntimeError(f"{package}: {source} contains {sorted(abis)} instead of {sorted(expected)}")
        yield name, {name: package}, dict(platform="android", architecture=",".join(architectures),
            configuration="both" if mode == "source" else mode, hcsr_linkage="static", dependencies=[])


def windows_bundle(root, mode, linkage, angle=False):
    output = root / "bin"
    suffix = "player" if linkage == "static" else "player_dynamic"
    stem = f"windows.template_{mode}.x86_64.{suffix}"
    name = f"windows_{mode}_x86_64.exe"
    files = {
        name: output / f"player.{stem}.exe",
        name[:-4] + ".console.exe": output / f"godot.{stem}.console.exe",
        "godot_runtime.dll": output / f"godot.{stem}.dll",
    }
    dependencies = ["godot_runtime.dll"]
    if linkage == "dynamic":
        for dll in HCSR_DLLS:
            files[dll] = output / dll
            dependencies.append(dll)
    for dll in ("D3D12Core", "d3d12SDKLayers", "WinPixEventRuntime", "accesskit"):
        path = output / (dll + ".dll")
        if path.is_file():
            files[dll + ".x86_64.dll"] = path
    if angle:
        for dll in ("libEGL", "libGLESv2"):
            files[dll + ".x86_64.dll"] = output / (dll + ".dll")
    return name, files, dict(dependencies=dependencies, platform="windows", architecture="x86_64",
                             configuration=mode, hcsr_linkage=linkage, player_abi=1)


def upscaler_bundles(root, platform, installed):
    """One for each upscaler, so an export unpacks only what it uses. The editor uses them too."""
    for upscaler, names in installed.items():
        yield names[0], {name: root / "bin" / name for name in names}, dict(
            platform="linux" if platform == "linuxbsd" else platform, architecture="x86_64", configuration="both",
            hcsr_linkage="none", dependencies=names, upscaler=upscaler)


def imported_bundle(manifest, revisions):
    """Import a previously built target with a pinned receipt from its native builder."""
    data = json.loads(manifest.read_text(encoding="utf-8-sig"))
    if any(data.get(key) != value for key, value in revisions.items()):
        raise RuntimeError(f"Engine or HCSR revision mismatch in {manifest}")
    name = data["template"]
    files = {}
    for filename, expected in data["files"].items():
        if not re.fullmatch(r"[a-zA-Z0-9_][a-zA-Z0-9._-]*", filename):
            raise RuntimeError(f"Invalid runtime filename: {filename}")
        path = manifest.parent / filename
        if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
            raise RuntimeError(f"Runtime checksum mismatch: {path}")
        files[filename] = path
    metadata = {k: data[k] for k in ("platform", "architecture", "configuration", "hcsr_linkage", "dependencies")}
    metadata.update({key: data[key] for key in OPTIONAL_METADATA if key in data})
    if "player_abi" in data:
        if data["player_abi"] != 1 or "godot_runtime.dll" not in metadata["dependencies"]:
            raise RuntimeError(f"Unsupported player layout in {manifest}")
        metadata["player_abi"] = 1
    return name, files, metadata


def editor_size(editor):
    """Size of the editor without the runtimes a previous build appended."""
    size = editor.stat().st_size
    if size < FOOTER.size:
        return size
    with editor.open("rb") as stream:
        stream.seek(size - FOOTER.size)
        length, magic = FOOTER.unpack(stream.read(FOOTER.size))
        if magic != MAGIC:
            return size
        stream.seek(size - FOOTER.size - length)
        index = json.loads(stream.read(length))
    return min(entry["offset"] for bundle in index["bundles"].values() for entry in bundle["files"].values())


def pack_app(app, revisions, bundles, identity="-"):
    """Store the runtimes in a Mac editor app. Its signature covers them, so sign it again."""
    resource = app / "Contents/Resources/export_runtimes.bin"
    resource.unlink(missing_ok=True)
    resource.touch()
    pack(resource, revisions, bundles)
    entitlements = Path(__file__).resolve().parent.parent / "misc/dist/macos/editor.entitlements"
    subprocess.run(["codesign", "-s", identity, "--deep", "--force", "--options=runtime",
                    "--entitlements", str(entitlements), str(app)], check=True)
    subprocess.run(["codesign", "--verify", "--deep", "--strict", str(app)], check=True)


def pack(editor, revisions, bundles):
    """Append the runtimes to the editor, replacing those of a previous build.

    SCons does not relink an editor whose sources are unchanged, so the file may
    already hold runtimes. Publish only complete builds.
    """
    if not bundles:
        raise RuntimeError("No export runtimes to embed.")
    index = dict(revisions, bundles={})
    blobs = {}
    with tempfile.TemporaryDirectory(dir=editor.parent) as temp:
        target = Path(temp) / editor.name
        shutil.copyfile(editor, target)
        os.truncate(target, editor_size(editor))
        with target.open("ab") as stream:
            for name, files, metadata in bundles:
                if not TEMPLATE.fullmatch(name) or name in index["bundles"] or name not in files:
                    raise RuntimeError(f"Invalid or duplicate export template: {name}")
                if not set(metadata["dependencies"]).issubset(files):
                    raise RuntimeError(f"Missing dependency for {name}")
                entries = {}
                for filename, path in files.items():
                    data = path.read_bytes()
                    if not 0 < len(data) <= 0x7fffffff:
                        raise RuntimeError(f"Unsupported runtime file size: {path}")
                    digest = hashlib.sha256(data).hexdigest()
                    if digest not in blobs:
                        packed = zlib.compress(data, level=3)
                        blobs[digest] = dict(sha256=digest, size=len(data), packed=len(packed), offset=stream.tell())
                        stream.write(packed)
                    entries[filename] = blobs[digest]
                index["bundles"][name] = dict(metadata, files=entries, **revisions)
            payload = json.dumps(index, sort_keys=True, separators=(",", ":")).encode()
            stream.write(b"\0" * (-(stream.tell() + len(payload) + FOOTER.size) % 8))
            stream.write(payload)
            stream.write(FOOTER.pack(len(payload), MAGIC))
        shutil.copymode(editor, target)
        os.replace(target, editor)
    print(f"Editor with export runtimes: {editor} ({editor.stat().st_size / 2**20:.1f} MiB)")
    return index
