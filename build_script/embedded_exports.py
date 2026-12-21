"""Build portable editor overlays. File offsets are relative to the start of the editor."""
import hashlib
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

MAGIC = b"GDEXP001"
FOOTER = struct.Struct("<I8s")
TEMPLATE = re.compile(r"windows_(debug|release)_(x86_64|arm64|x86_32)\.exe|linux_(debug|release)\.(x86_64|arm64|x86_32)|macos\.zip|android_(debug\.apk|release\.apk|source\.zip)|web_\w+\.zip")
MODES = ("debug", "release")
HCSR_DLLS = ("hcsr_scene.dll", "hcsr_render_d3d12.dll", "hcsr_render_vulkan.dll")


def identity(root):
    def revision(directory):
        return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=directory, text=True).strip()

    return {"engine": revision(root), "hcsr": revision(root / "thirdparty/hcsr_newest"),
            "cgd_abi": 4}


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
                              f"macos_template.app/Contents/MacOS/godot_macos_{mode}.{architecture}")
        yield "macos.zip", {"macos.zip": package}, dict(platform=platform, architecture=architecture,
            configuration="both" if len(modes) == 2 else modes[0], hcsr_linkage=linkage, dependencies=[])
        return
    for mode in modes:
        name = f"linux_{mode}.{architecture}"
        files = {name: output / f"godot.linuxbsd.template_{mode}.{architecture}.player"}
        if linkage == "dynamic":
            for lib in ("libhcsr_scene.so", "libhcsr_render_vulkan.so", "libhcsr_native_codecs.so"):
                files[lib] = output / lib
        # The Linux exporter already copies shared HCSR libraries from the template directory.
        yield name, files, dict(platform="linux", architecture=architecture, configuration=mode,
                                hcsr_linkage=linkage, dependencies=[])


def android_bundles(root, architecture):
    abi = {"arm32": "armeabi-v7a", "arm64": "arm64-v8a"}[architecture]
    for mode in (*MODES, "source"):
        name = "android_source.zip" if mode == "source" else f"android_{mode}.apk"
        package = root / "bin" / name
        with zipfile.ZipFile(package) as archive:
            if mode == "source":
                for variant in MODES:
                    if not any(path.endswith(f"godot-lib.template_{variant}.aar") for path in archive.namelist()):
                        raise RuntimeError(f"Missing {variant} AAR in {package}")
            elif f"lib/{abi}/libgodot_android.so" not in archive.namelist():
                raise RuntimeError(f"Missing {abi} engine in {package}")
        yield name, {name: package}, dict(platform="android", architecture=architecture,
                                          configuration=mode, hcsr_linkage="static", dependencies=[])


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
    if "player_abi" in data:
        if data["player_abi"] != 1 or "godot_runtime.dll" not in metadata["dependencies"]:
            raise RuntimeError(f"Unsupported player layout in {manifest}")
        metadata["player_abi"] = 1
    return name, files, metadata


def pack(editor, destination, revisions, bundles):
    # Publish only complete builds. Keep the original SCons target unmodified.
    index = dict(revisions, bundles={})
    blobs = {}
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        target = Path(temp) / destination.name
        shutil.copyfile(editor, target)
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
        os.replace(target, destination)
    print(f"Portable editor: {destination} ({destination.stat().st_size / 2**20:.1f} MiB)")
    return index
