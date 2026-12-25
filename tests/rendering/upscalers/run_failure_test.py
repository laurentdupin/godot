#!/usr/bin/env python3
"""Checks the picture when an upscaler starts but then fails, with an adapter that always does.

    python tests/rendering/upscalers/run_failure_test.py path/to/godot [--gpu-index 0 --gpu-validation]
"""

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / "build_script"))
import dependencies  # noqa: E402


def build(folder):
    source = str(HERE / "failing_adapter.cpp")
    vulkan = str(ROOT / "thirdparty/vulkan/include")
    if sys.platform == "win32":
        environment = dependencies.compiler_environment(dict(os.environ))
        path = next(value for key, value in environment.items() if key.upper() == "PATH")
        command = [shutil.which("cl", path=path), "/nologo", "/std:c++17", "/EHsc", "/LD", f"/I{vulkan}", source,
                   "/Fe:godot_xess_vk.dll"]
    else:
        environment = None
        command = ["g++", "-std=c++17", "-fPIC", "-shared", f"-I{vulkan}", source, "-ldl", "-o", "libgodot_xess_vk.so"]
    subprocess.run(command, cwd=folder, env=environment, check=True)


def main():
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        build(folder)
        # The engine looks for adapters beside the executable first.
        source = Path(sys.argv[1]).resolve()
        editor = folder / source.name
        try:
            os.link(source, editor)
        except OSError:
            shutil.copy2(source, editor)
        (folder / "_sc_").touch()
        project = folder / "project"
        shutil.copytree(HERE, project, ignore=shutil.ignore_patterns(".godot"))
        result = subprocess.run([str(editor), "--path", str(project), "--rendering-driver", "vulkan", *sys.argv[2:],
                                 "--", "failure"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, encoding="utf-8", errors="replace")
        print(result.stdout)
        if "Always fails" not in result.stdout or "UPSCALER TEST: PASSED" not in result.stdout:
            print("FAILED: the adapter wasn't used, or its test failed")
            return 1
        return result.returncode


if __name__ == "__main__":
    sys.exit(main())
