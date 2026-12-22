#!/usr/bin/env python3
"""Link native CGD that uses the C math library for Android arm64. Needs the Android NDK."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

SCRIPTS = {
    "exponent": "static native float probe(float x) { return exp(x); }",
    "logarithm": "static native float probe(float x) { return log(x) + pow(x, 1.5); }",
}


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--godot", type=Path, required=True)
    options = args.parse_args()
    environment = {key: value for key, value in os.environ.items() if key != "CCC_OVERRIDE_OPTIONS"}
    with tempfile.TemporaryDirectory(prefix="cgd-android-math-") as folder:
        project = Path(folder)
        for name, body in SCRIPTS.items():
            (project / f"{name}.cgd").write_text("native {\n#include <math.h>\n}\n" + body + "\n", encoding="utf-8")
        (project / "project.godot").write_text("""config_version=5
[rendering]
textures/vram_compression/import_etc2_astc=true
""", encoding="utf-8")
        (project / "export_presets.cfg").write_text("""[preset.0]
name="Android"
platform="Android"
export_filter="all_resources"
include_filter=""
exclude_filter=""
script_export_mode=2

[preset.0.options]
architectures/arm64-v8a=true
architectures/x86_64=false
""", encoding="utf-8")
        # The pack is made without the APK, but the native library is linked all the same.
        result = subprocess.run([str(options.godot.resolve()), "--headless", "--verbose", "--path", str(project),
                                 "--export-pack", "Android", str(project / "game.zip")], env=environment,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8",
                                errors="replace", timeout=300)
        compiled = all(f"Compiling CGD native export object: res://{name}.cgd" in result.stdout for name in SCRIPTS)
        if result.returncode or not compiled:
            raise SystemExit(result.stdout)
        print("CGD_ANDROID_MATH_OK")


if __name__ == "__main__":
    main()
