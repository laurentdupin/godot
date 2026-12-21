"""Locate and check the Android SDK, pinned NDK and JDK before compiling anything."""
import os
from pathlib import Path
import re
import sys

ABIS = {"arm32": "armeabi-v7a", "arm64": "arm64-v8a"}
# Gradle 8.14 runs on Java 17 (which it compiles for) up to 24.
JAVA_VERSIONS = range(17, 25)


def requirements(root):
    config = (root / "platform/android/java/app/config.gradle").read_text(encoding="utf-8")

    def find(pattern):
        match = re.search(pattern, config)
        if not match:
            raise RuntimeError(f"Cannot read {pattern} from the Android Gradle configuration.")
        return match[1]

    return {
        "ndk": find(r"ndkVersion\s*:\s*'([^']+)'"),
        "platform": "android-" + find(r"compileSdk\s*:\s*(\d+)"),
        "build_tools": os.environ.get("ANDROID_BUILD_TOOLS_VERSION") or find(r"buildTools\s*:[^\n]*\?:\s*'([^']+)'"),
    }


def sdk_problems(sdk, required):
    """An NDK directory without its metadata is incomplete, or a link to a removed installation."""
    problems = []
    properties = sdk / "ndk" / required["ndk"] / "source.properties"
    if not properties.is_file() or required["ndk"] not in properties.read_text(encoding="utf-8"):
        problems.append(f"ndk;{required['ndk']}")
    if not (sdk / "platforms" / required["platform"] / "android.jar").is_file():
        problems.append(f"platforms;{required['platform']}")
    if not (sdk / "build-tools" / required["build_tools"] / "source.properties").is_file():
        problems.append(f"build-tools;{required['build_tools']}")
    return problems


def find_sdk(required, environment):
    configured = [environment[key] for key in ("ANDROID_HOME", "ANDROID_SDK_ROOT") if environment.get(key)]
    local = Path(environment["LOCALAPPDATA"]) / "Android/Sdk" if environment.get("LOCALAPPDATA") else None
    # Never replace a configured SDK by another one without saying so.
    candidates = [Path(path) for path in configured[:1]] or ([local] if local else [])
    for sdk in candidates:
        problems = sdk_problems(sdk, required)
        if not problems:
            return sdk
        raise RuntimeError(f"The Android SDK in {sdk} lacks: {', '.join(problems)}. "
                           "Install these packages with Android Studio's SDK Manager, or set ANDROID_HOME.")
    raise RuntimeError("No Android SDK found. Install Android Studio or set ANDROID_HOME.")


def java_version(home):
    try:
        text = (home / "release").read_text(encoding="utf-8")
    except OSError:
        return 0
    match = re.search(r'^JAVA_VERSION="(\d+)', text, re.MULTILINE)
    executable = home / "bin" / ("java.exe" if sys.platform == "win32" else "java")
    return int(match[1]) if match and executable.is_file() else 0


def java_candidates(environment):
    if environment.get("JAVA_HOME"):
        yield Path(environment["JAVA_HOME"])
    programs = Path(environment.get("ProgramFiles", "C:/Program Files"))
    for vendor in ("Eclipse Adoptium", "Java", "OpenJDK", "Microsoft", "Zulu", "Amazon Corretto"):
        if (programs / vendor).is_dir():
            yield from sorted((programs / vendor).iterdir(), reverse=True)
    jdks = Path.home() / ".jdks"
    if jdks.is_dir():
        yield from sorted(jdks.iterdir(), reverse=True)
    yield programs / "Android/Android Studio/jbr"
    yield from sorted((programs / "Unity/Hub/Editor").glob("*/Editor/Data/PlaybackEngines/AndroidPlayer/OpenJDK"),
                      reverse=True)


def find_java(environment):
    found = [(java_version(home), home) for home in java_candidates(environment)]
    for wanted in JAVA_VERSIONS:
        for version, home in found:
            if version == wanted:
                return home
    raise RuntimeError("Android packaging needs a JDK 17 (up to 24). Install one or set JAVA_HOME to it.")


def environment(root, base):
    """Return the build environment and a description of the selected tools."""
    required = requirements(root)
    sdk = find_sdk(required, base)
    java = find_java(base)
    result = dict(base, ANDROID_HOME=str(sdk), ANDROID_SDK_ROOT=str(sdk), JAVA_HOME=str(java))
    # Gradle looks for a scons command even when it does not compile native code.
    result["PATH"] = str(Path(sys.executable).parent) + os.pathsep + base.get("PATH", "")
    return result, f"NDK {required['ndk']}, {required['platform']}, build-tools {required['build_tools']}, Java {java_version(java)}"
