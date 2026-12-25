import hashlib
import http.server
import io
import os
from pathlib import Path
import re
import tarfile
import tempfile
import threading
import unittest
from unittest.mock import patch
import zipfile

import dependencies

GODOT_ROOT = Path(__file__).resolve().parent.parent
PLATFORMS = (("windows", "x86_64"), ("windows", "arm64"), ("linuxbsd", "x86_64"), ("linuxbsd", "arm64"),
             ("macos", "x86_64"), ("macos", "arm64"))


def folders(*arguments, **options):
    options = {"html_renderer": False, "mono": False, "angle": False, "arguments": [], **options}
    return {package.folder for package in dependencies.required(*arguments, **options)}


class InstallTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        patcher = patch.object(dependencies, "ROOT", self.folder / "deps")
        patcher.start()
        self.addCleanup(patcher.stop)

    def package(self, text, name="tool", subfolder="top/inner"):
        archive = self.folder / f"{text}.zip"
        with zipfile.ZipFile(archive, "w") as stream:
            stream.writestr("top/inner/file.txt", text)
            stream.writestr("top/other.txt", "not kept")
        return dependencies.Package(name, archive.as_uri(), hashlib.sha256(archive.read_bytes()).hexdigest(), subfolder)

    def test_installs_once_and_replaces_other_versions(self):
        first, second = self.package("one"), self.package("two")
        folder = dependencies.install(first)
        self.assertEqual((folder / "file.txt").read_text(), "one")
        self.assertEqual(sorted(path.name for path in folder.iterdir()), [".installed", "file.txt"])
        with patch.object(dependencies.urllib.request, "urlopen", side_effect=AssertionError("It downloads again")):
            dependencies.install(first)
        (folder / "stale.txt").touch()
        dependencies.install(second)
        self.assertEqual((folder / "file.txt").read_text(), "two")
        self.assertFalse((folder / "stale.txt").exists())
        self.assertEqual([path.name for path in dependencies.ROOT.iterdir()], ["tool"])

    def test_wrong_file_is_refused(self):
        good = self.package("one")
        dependencies.install(good)
        with self.assertRaisesRegex(RuntimeError, "isn't the expected file"):
            dependencies.install(self.package("two")._replace(digest="0" * 64))
        self.assertEqual((dependencies.ROOT / "tool/file.txt").read_text(), "one")
        self.assertEqual([path.name for path in dependencies.ROOT.iterdir()], ["tool"])

    def test_failed_download_names_the_address(self):
        with self.assertRaisesRegex(RuntimeError, "Can't download http://127.0.0.1:9/a.zip"):
            with patch.object(dependencies.time, "sleep"):
                dependencies.install(dependencies.Package("tool", "http://127.0.0.1:9/a.zip", "0" * 64))

    def test_lost_connection_is_resumed(self):
        data = os.urandom(300000)
        requests = []

        class Server(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                start = int((self.headers.get("Range") or "bytes=0-")[6:-1])
                requests.append(start)
                self.send_response(206 if start else 200)
                self.send_header("Content-Length", str(len(data) - start))
                self.end_headers()
                self.wfile.write(data[start:start + 120000])

            def log_message(self, *_):
                pass

        server = http.server.HTTPServer(("127.0.0.1", 0), Server)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        with patch.object(dependencies.time, "sleep"):
            dependencies.download(f"http://127.0.0.1:{server.server_port}/a", hashlib.sha256(data).hexdigest(), self.folder / "a")
        self.assertEqual((self.folder / "a").read_bytes(), data)
        self.assertEqual(requests, [0, 120000, 240000])

    def test_tar_and_sha512(self):
        archive = self.folder / "a.tar.gz"
        with tarfile.open(archive, "w:gz") as stream:
            info = tarfile.TarInfo("run")
            info.mode, info.size = 0o755, 2
            stream.addfile(info, io.BytesIO(b"hi"))
        folder = dependencies.install(dependencies.Package("tool", archive.as_uri(), hashlib.sha512(archive.read_bytes()).hexdigest()))
        self.assertEqual((folder / "run").read_bytes(), b"hi")
        if os.name != "nt":
            self.assertTrue(os.access(folder / "run", os.X_OK))


class RequiredTests(unittest.TestCase):
    def test_every_supported_computer_has_its_tools(self):
        for platform, architecture in PLATFORMS:
            with self.subTest(platform=platform, architecture=architecture), \
                    patch.object(dependencies, "host_architecture", return_value=architecture):
                found = folders(platform, architecture, html_renderer=True, mono=True)
                self.assertLessEqual({"accesskit", "dotnet"}, found)
                self.assertEqual("llvm" in found, platform != "linuxbsd")
                self.assertEqual("moltenvk" in found, platform == "macos")
                self.assertEqual({"pix", "agility_sdk", f"mesa-{architecture}-msvc"} <= found, platform == "windows")
                self.assertEqual(folders(platform, architecture) & {"dotnet", "llvm"}, set())

    def test_options_of_the_user_win(self):
        found = folders("windows", "x86_64", arguments=["d3d12=no", "accesskit_sdk_path=C:/ak"])
        self.assertEqual(found, set())
        self.assertEqual(folders("windows", "x86_64", arguments=["accesskit=no", "mesa_libs=C:/mesa"]), {"pix", "agility_sdk"})
        self.assertEqual(folders("macos", "arm64", arguments=["use_volk=yes", "angle=no"]), {"accesskit"})

    def test_scons_gets_the_folders(self):
        packages = dependencies.required("windows", "x86_64", False, False, True, [])
        arguments = dict(argument.split("=", 1) for argument in dependencies.scons_arguments(packages))
        self.assertEqual(set(arguments), {"accesskit_sdk_path", "pix_path", "agility_sdk_path", "mesa_libs", "angle_libs"})
        # Godot adds "-x86_64-msvc" to this one.
        self.assertEqual(arguments["mesa_libs"], str(dependencies.ROOT / "mesa"))

    def test_old_python_is_replaced_on_macos_only(self):
        source = (GODOT_ROOT / "SConstruct").read_text(encoding="utf-8")
        self.assertIn("EnsurePythonVersion({}, {})".format(*dependencies.MINIMUM_PYTHON), source)
        self.assertEqual(dependencies.build_python("macos", (3, 10)), dependencies.sys.executable)
        with patch.object(dependencies, "install", side_effect=lambda package: Path(package.folder)):
            self.assertEqual(Path(dependencies.build_python("macos", (3, 9))), Path("python/bin/python3"))
        with self.assertRaisesRegex(RuntimeError, "Python 3.10 or newer"):
            dependencies.build_python("linuxbsd", (3, 9))

    def test_environment_uses_the_installed_tools_first(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(dependencies, "ROOT", Path(folder)):
            for name in ("dotnet", "llvm"):
                (Path(folder) / name).mkdir()
            result = dependencies.environment({"PATH": "system", "USERPROFILE": folder})
            paths = result["PATH"].split(os.pathsep)
            self.assertEqual(paths[-1], "system")
            self.assertLessEqual({str(Path(folder) / "dotnet"), str(Path(folder) / "llvm/bin")}, set(paths))
            self.assertEqual(result["DOTNET_ROOT"], str(Path(folder) / "dotnet"))
            expected = ".nuget/packages" if os.name == "nt" else "nuget"
            self.assertEqual(Path(result["NUGET_PACKAGES"]), Path(folder) / expected)

    def test_versions_match_the_installers_of_godot(self):
        version = dependencies.version_in_script
        d3d12 = "install_d3d12_sdk_windows.py"
        self.assertIn(version("install_accesskit.py", "ac_version"), dependencies.ACCESSKIT.url)
        self.assertIn(version(d3d12, "mesa_version"), dependencies.MESA["x86_64"].url)
        self.assertIn(version(d3d12, "pix_version"), dependencies.PIX.url)
        self.assertIn(version(d3d12, "agility_sdk_version"), dependencies.AGILITY.url)
        self.assertIn(version("install_angle.py", "angle_version").replace("/", "%2F"), dependencies.ANGLE["arm64-macos"].url)

    def test_everything_is_pinned(self):
        packages = [dependencies.ACCESSKIT, dependencies.PIX, dependencies.AGILITY, dependencies.MOLTENVK]
        for table in (dependencies.MESA, dependencies.ANGLE, dependencies.DOTNET_SDK, dependencies.LLVM):
            packages += table.values()
        for package in packages:
            self.assertTrue(package.url.startswith("https://"))
            self.assertRegex(package.digest, r"^([0-9a-f]{64}|[0-9a-f]{128})$")
        requirements = (GODOT_ROOT / "build_script/requirements.txt").read_text()
        for entry in re.split(r"\n(?=\w)", requirements.partition("\n")[2]):
            self.assertRegex(entry, r"^\w+==[\d.]+[^\n]*\\\n +--hash=sha256:[0-9a-f]{64}")


class LinuxPackageTests(unittest.TestCase):
    def check(self, present, has_environment=True):
        with patch.object(dependencies.shutil, "which", side_effect=lambda name: name if name in present else None), \
                patch.object(dependencies.importlib.util, "find_spec", return_value=None), \
                patch.object(dependencies.subprocess, "run") as run:
            run.return_value.returncode = 0
            dependencies.check_linux_packages(True, has_environment)

    def test_prints_the_command(self):
        with self.assertRaisesRegex(RuntimeError, "sudo apt-get install build-essential pkg-config libwayland-bin zlib1g-dev python3-venv$"):
            self.check({"apt-get"}, False)
        with self.assertRaisesRegex(RuntimeError, "sudo dnf install wayland-devel$"):
            self.check({"dnf", "g++", "make", "pkg-config"})

    def test_complete_system(self):
        self.check({"apt-get", "g++", "make", "pkg-config", "wayland-scanner"})


class UpscalerTests(unittest.TestCase):
    def setUp(self):
        import importlib.util
        spec = importlib.util.spec_from_file_location("upscalers", GODOT_ROOT / "misc/upscalers/build.py")
        self.module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.module)

    def test_files_are_pinned_and_licensed(self):
        pinned = {line.split()[1] for line in (GODOT_ROOT / "misc/upscalers/sdk.sha256").read_text().splitlines()}
        for table in (self.module.WINDOWS, self.module.LINUX):
            for provider, (libraries, runtimes) in table.items():
                with self.subTest(provider=provider):
                    self.assertLessEqual({*libraries, *runtimes.values()}, pinned)
                    self.assertTrue(any("license" in name for name in runtimes))


if __name__ == "__main__":
    unittest.main()
