"""Unix NativeAOT host linking for HCSR."""

import glob
import os
import subprocess


def unix_link_flags(platform, initializer, archive):
    if platform == "linuxbsd":
        return ["-Wl,-z,nostart-stop-gc", initializer, archive, "-ldl", "-lpthread", "-lm", "-lz", "-lrt"]
    if platform == "macos":
        flags = ["-mmacosx-version-min=12.0", initializer, archive]
        for framework in ("CoreFoundation", "Foundation", "GSS", "Metal", "QuartzCore", "Network", "Security"):
            flags += ["-framework", framework]
        return flags + ["-lz"]
    raise ValueError("Unsupported Unix HCSR platform: " + platform)


def newest_target_supported(renderer, platform, architecture):
    if renderer not in ("hcsr_newest", "hcsr_newest_dll"):
        return False
    if platform == "windows":
        return architecture == "x86_64"
    if platform == "android":
        return renderer == "hcsr_newest" and architecture in ("arm32", "arm64")
    if platform == "linuxbsd":
        return architecture in ("x86_64", "arm64")
    return (renderer == "hcsr_newest" and platform in ("linuxbsd", "macos")
            and architecture in ("x86_64", "arm64"))


def unwinder_renames(runtime_symbols, ndk_symbols):
    """Names that NativeAOT and the NDK both define for their own libunwind.

    The _Unwind_* C++ exception API stays shared: only the NDK provides it on ARM64.
    """
    return sorted(name for name in set(runtime_symbols) & set(ndk_symbols)
        if "unw" in name.lower() and not name.startswith("_Unwind_"))


def _defined_symbols(nm, archive):
    output = subprocess.run([nm, "--defined-only", "--extern-only", "--format=just-symbols", archive],
        check=True, capture_output=True, text=True).stdout
    return [line.strip() for line in output.splitlines() if line.strip() and not line.endswith(":")]


def isolate_unwinder(ndk_root, archive, output):
    """Give NativeAOT's libunwind private names, so that it can be linked beside the NDK's.

    Both runtimes carry their own version. Sharing symbols either fails to link (NDK 29)
    or runs one version's code on the other's state.
    """
    toolchain = os.path.join(ndk_root, "toolchains", "llvm", "prebuilt", "windows-x86_64")
    unwinders = glob.glob(os.path.join(toolchain, "lib", "clang", "*", "lib", "linux", "aarch64", "libunwind.a"))
    if len(unwinders) != 1:
        raise RuntimeError("Expected one ARM64 libunwind.a in the Android NDK: %s" % ndk_root)
    nm = os.path.join(toolchain, "bin", "llvm-nm.exe")
    renames = unwinder_renames(_defined_symbols(nm, archive), _defined_symbols(nm, unwinders[0]))
    if not renames:
        raise RuntimeError("No libunwind symbols were found in %s" % archive)
    symbols = output + ".symbols"
    with open(symbols, "w", encoding="utf-8", newline="\n") as file:
        file.writelines("%s hcsr_aot_%s\n" % (name, name) for name in renames)
    temporary = output + ".tmp"
    subprocess.run([os.path.join(toolchain, "bin", "llvm-objcopy.exe"), "--redefine-syms=" + symbols,
        archive, temporary], check=True)
    os.replace(temporary, output)
