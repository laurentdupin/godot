"""Build optional Windows x64 Vulkan adapters from pinned SDK inputs."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import urllib.request

HERE = Path(__file__).resolve().parent
SOURCES = {
    "amd": "GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v2.4.0",
    "nv": "NVIDIA/DLSS/v310.9.16",
    "intel": "intel/xess/v3.0.2",
}
PROVIDERS = {
    "fsr4": ("amd", []),
    "dlss45": ("nv", ["nv/lib/Windows_x86_64/x64/nvsdk_ngx_s.lib"]),
    "xess": ("intel", ["intel/lib/libxess.lib"]),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--provider", action="append", choices=PROVIDERS)
    parser.add_argument("--sdk", type=Path, default=Path(os.environ["LOCALAPPDATA"]) / "Godot/UpscaleSDK")
    parser.add_argument("--vulkan", type=Path, default=os.environ.get("VULKAN_SDK"))
    parser.add_argument("--out", type=Path, default=HERE.parents[1] / "bin")
    args = parser.parse_args()
    if not shutil.which("cl"):
        parser.error("Run from an x64 Visual Studio Native Tools prompt.")
    if not args.vulkan or not (args.vulkan / "Lib/vulkan-1.lib").is_file():
        parser.error("Pass --vulkan with the installed LunarG SDK directory.")

    providers = args.provider or list(PROVIDERS)
    root = args.sdk.resolve()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    runtimes = []
    for line in (HERE / "sdk.sha256").read_text().splitlines():
        digest, name = line.split()
        vendor, relative = name.split("/", 1)
        if vendor not in {PROVIDERS[p][0] for p in providers}:
            continue
        path = root / name
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            url = f"https://raw.githubusercontent.com/{SOURCES[vendor]}/{relative}"
            print("Fetching", url)
            with urllib.request.urlopen(url, timeout=120) as response:
                data = response.read()
            if hashlib.sha256(data).hexdigest() != digest:
                raise RuntimeError(f"Unexpected digest for {name}")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        if path.suffix == ".dll":
            runtimes.append(path)

    vulkan = args.vulkan.resolve()
    includes = {"fsr4": "amd/Kits/FidelityFX", "dlss45": "nv/include", "xess": "intel/inc"}
    with tempfile.TemporaryDirectory() as work:
        for provider in providers:
            libs = [str(root / name) for name in PROVIDERS[provider][1]]
            subprocess.run(
                ["cl", "/nologo", "/std:c++17", "/O2", "/EHsc", "/MT", "/LD", "/D_WINDOWS",
                 f"/I{vulkan / 'Include'}", f"/I{root / includes[provider]}", str(HERE / f"{provider}.cpp"),
                 str(vulkan / "Lib/vulkan-1.lib"), *libs, "advapi32.lib", "shell32.lib", "user32.lib",
                 f"/Fe:godot_{provider}_vk.dll"],
                cwd=work, check=True,
            )
        for path in [*runtimes, *Path(work).glob("*.dll")]:
            shutil.copy2(path, out / path.name)
            print("Installed", out / path.name)


if __name__ == "__main__":
    main()
