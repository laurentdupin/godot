"""Build the upscaler adapters for this computer from pinned SDK files. build_script/build.py runs this."""

import argparse
import filecmp
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "build_script"))

import dependencies  # noqa: E402

URLS = {
    "amd": "GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/v2.4.0",
    "nv": "NVIDIA/DLSS/v310.9.16",
    "intel": "intel/xess/v3.0.2",
}
INCLUDES = {"fsr4": "amd/Kits/FidelityFX", "dlss45": "nv/include", "xess": "intel/inc"}
# What to link, and what to put next to the adapter. Exports get the licenses too.
WINDOWS = {
    "fsr4": ([], {
        "amd_fidelityfx_loader_vk.dll": "amd/Kits/FidelityFX/signedbin/amd_fidelityfx_loader_vk.dll",
        "amd_fidelityfx_upscaler_vk.dll": "amd/Kits/FidelityFX/signedbin/amd_fidelityfx_upscaler_vk.dll",
        "fsr4_license.md": "amd/Kits/FidelityFX/docs/license.md",
    }),
    "dlss45": (["nv/lib/Windows_x86_64/x64/nvsdk_ngx_s.lib"], {
        "nvngx_dlss.dll": "nv/lib/Windows_x86_64/rel/nvngx_dlss.dll",
        "dlss45_license.txt": "nv/LICENSE.txt",
    }),
    "xess": (["intel/lib/libxess.lib"], {
        "libxess.dll": "intel/bin/libxess.dll",
        "xess_license.txt": "intel/LICENSE.txt",
        "xess_third_party.txt": "intel/third-party-programs.txt",
    }),
}
LINUX = {
    "dlss45": (["nv/lib/Linux_x86_64/libnvsdk_ngx.a"], {
        "libnvidia-ngx-dlss.so.310.9.16": "nv/lib/Linux_x86_64/rel/libnvidia-ngx-dlss.so.310.9.16",
        "dlss45_license.txt": "nv/LICENSE.txt",
    }),
}


def providers():
    """The upscalers that exist for this computer."""
    if dependencies.host_architecture() != "x86_64":
        return {}
    return WINDOWS if sys.platform == "win32" else LINUX if sys.platform.startswith("linux") else {}


def adapter_name(provider):
    return f"godot_{provider}_vk.dll" if sys.platform == "win32" else f"libgodot_{provider}_vk.so"


def fetch(provider):
    """Download the SDK files that the provider needs, unless they are already there."""
    sdk = dependencies.ROOT / "upscalers/sdk"
    libraries, runtimes = providers()[provider]
    needed = {*libraries, *runtimes.values()}
    for line in (HERE / "sdk.sha256").read_text().splitlines():
        digest, name = line.split()
        if name not in needed and not name.startswith(INCLUDES[provider] + "/"):
            continue
        # The folder of the AMD headers holds binaries too.
        if name not in needed and not name.endswith(".h"):
            continue
        path = sdk / name
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            vendor, relative = name.split("/", 1)
            dependencies.download(f"https://raw.githubusercontent.com/{URLS[vendor]}/{relative}", digest, path)
    return sdk


def compile_adapter(provider, sdk, environment):
    """The result is kept until a source changes, so it always has the ABI of this engine."""
    vulkan = ROOT / "thirdparty/vulkan/include"
    sources = [HERE / f"{provider}.cpp", HERE / "common.h", HERE / "sdk.sha256", Path(__file__),
               ROOT / "servers/rendering/renderer_rd/effects/vendor_upscaler_api.h", vulkan / "vulkan/vulkan_core.h"]
    digest = hashlib.sha256(b"".join(path.read_bytes().replace(b"\r\n", b"\n") for path in sources)).hexdigest()
    result = dependencies.ROOT / "upscalers" / sys.platform / digest[:16] / adapter_name(provider)
    if result.is_file():
        return result
    print("Building", result.name, flush=True)
    libraries = [str(sdk / name) for name in providers()[provider][0]]
    includes = [str(vulkan), str(sdk / INCLUDES[provider])]
    result.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=result.parent) as work:
        if sys.platform == "win32":
            environment = environment or dependencies.compiler_environment(dict(os.environ))
            path = next(value for key, value in environment.items() if key.upper() == "PATH")
            command = [shutil.which("cl", path=path), "/nologo", "/std:c++17", "/O2", "/EHsc", "/MT", "/LD", "/D_WINDOWS",
                       *(f"/I{folder}" for folder in includes), str(HERE / f"{provider}.cpp"), *libraries,
                       "advapi32.lib", "shell32.lib", "user32.lib", f"/Fe:{result.name}"]
        else:
            # The game may have another version of the C++ library.
            (Path(work) / "exports").write_text("{ global: godot_upscale_api; local: *; };")
            command = ["g++", "-std=c++17", "-O2", "-fPIC", "-shared", "-fvisibility=hidden", "-static-libstdc++", "-static-libgcc",
                       *(f"-I{folder}" for folder in includes), str(HERE / f"{provider}.cpp"), *libraries,
                       "-ldl", "-pthread", "-Wl,--version-script=exports", "-Wl,--no-undefined", "-s", "-o", result.name]
        if subprocess.run(command, cwd=work, env=environment).returncode:
            raise RuntimeError(f"Can't build {result.name}.")
        os.replace(Path(work) / result.name, result)
    return result


def build(out, selected=None):
    """Returns the names of the files of each upscaler. The adapter is the first one."""
    installed = {}
    environment = None
    for provider in selected or providers():
        sdk = fetch(provider)
        adapter = compile_adapter(provider, sdk, environment)
        files = {adapter.name: adapter}
        files.update((name, sdk / source) for name, source in providers()[provider][1].items())
        out.mkdir(parents=True, exist_ok=True)
        for name, source in files.items():
            target = out / name
            if not target.is_file() or not filecmp.cmp(source, target, shallow=False):
                try:
                    shutil.copyfile(source, target)
                except PermissionError as error:
                    raise RuntimeError(f"Can't replace {target}. Close the programs that use it.") from error
                print("Installed", target, flush=True)
        installed[provider] = list(files)
    return installed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--provider", action="append", choices=list(providers()))
    parser.add_argument("--out", type=Path, default=ROOT / "bin")
    args = parser.parse_args()
    if not providers():
        parser.error("None of these upscalers exists for this computer.")
    build(args.out.resolve(), args.provider)


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as error:
        raise SystemExit(str(error))
