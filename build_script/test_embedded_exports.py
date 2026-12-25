import hashlib
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch
import zipfile
import zlib

import android_toolchain
import embedded_exports as exports


class PortableEditorTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.editor = self.root / "editor"
        self.editor.write_bytes(b"editor")
        self.revisions = {"engine": "a" * 40, "hcsr": "b" * 40, "cgd_abi": 4}

    def bundle(self, mode):
        name = f"windows_{mode}_x86_64.exe"
        player = self.root / name
        player.write_bytes(mode.encode())
        runtime = self.root / "godot_runtime.dll"
        runtime.write_bytes(b"same dependency")
        return name, {name: player, runtime.name: runtime}, dict(platform="windows", architecture="x86_64",
            configuration=mode, hcsr_linkage="static", player_abi=1, dependencies=[runtime.name])

    def test_roundtrip(self):
        bundles = [self.bundle(mode) for mode in exports.MODES]
        exports.pack(self.editor, self.revisions, bundles)
        data = self.editor.read_bytes()
        self.assertTrue(data.startswith(b"editor"))
        self.assertEqual(len(data) % 8, 0)
        size, magic = exports.FOOTER.unpack(data[-12:])
        self.assertEqual(magic, b"GDEXP001")
        index = json.loads(data[-12-size:-12])
        offsets = set()
        for name, files, _ in bundles:
            for filename, path in files.items():
                entry = index["bundles"][name]["files"][filename]
                start = entry["offset"]
                offsets.add(start)
                decoded = zlib.decompress(data[start:start + entry["packed"]])
                self.assertEqual(decoded, path.read_bytes())
                self.assertEqual(hashlib.sha256(decoded).hexdigest(), entry["sha256"])
        self.assertEqual(len(offsets), 3)

    def test_failed_build_preserves_previous_editor(self):
        bundle = self.bundle("debug")
        exports.pack(self.editor, self.revisions, [bundle])
        previous = self.editor.read_bytes()
        for bundles in ([bundle, bundle], []):
            with self.assertRaises(RuntimeError):
                exports.pack(self.editor, self.revisions, bundles)
            self.assertEqual(self.editor.read_bytes(), previous)

    def test_repacking_replaces_previous_runtimes(self):
        debug, release = (self.bundle(mode) for mode in exports.MODES)
        exports.pack(self.editor, self.revisions, [release])
        expected = self.editor.read_bytes()
        exports.pack(self.editor, self.revisions, [debug, release])
        self.assertNotEqual(self.editor.read_bytes(), expected)
        exports.pack(self.editor, self.revisions, [release])
        self.assertEqual(self.editor.read_bytes(), expected)
        self.assertEqual(exports.editor_size(self.editor), len(b"editor"))

    def test_upscalers(self):
        installed = {"fsr4": ["godot_fsr4_vk.dll", "amd.dll", "fsr4_license.md"], "xess": ["godot_xess_vk.dll"]}
        (self.root / "bin").mkdir()
        for name in sum(installed.values(), []):
            (self.root / "bin" / name).write_text(name)
        bundles = list(exports.upscaler_bundles(self.root, "windows", installed))
        index = exports.pack(self.editor, self.revisions, [self.bundle("release"), *bundles])
        info = index["bundles"]["godot_fsr4_vk.dll"]
        self.assertEqual((info["upscaler"], info["platform"], info["architecture"]), ("fsr4", "windows", "x86_64"))
        # The exporter copies these, and they include the license.
        self.assertEqual(set(info["dependencies"]), set(info["files"]))
        exports.write_receipt(self.root / "dist", self.revisions, bundles[0])
        imported = exports.imported_bundle(self.root / "dist/godot_fsr4_vk.dll/runtime.json", self.revisions)
        self.assertEqual(imported[2]["upscaler"], "fsr4")
        exports.pack(self.editor, self.revisions, [imported])

    def test_import_identity_and_dependencies(self):
        bundle = self.bundle("release")
        exports.write_receipt(self.root / "dist", self.revisions, bundle)
        receipt = self.root / "dist" / bundle[0] / "runtime.json"
        imported = exports.imported_bundle(receipt, self.revisions)
        self.assertEqual(imported[2], bundle[2])
        for key in self.revisions:
            with self.assertRaises(RuntimeError):
                exports.imported_bundle(receipt, {**self.revisions, key: "other"})
        (receipt.parent / "godot_runtime.dll").write_bytes(b"changed")
        with self.assertRaises(RuntimeError):
            exports.imported_bundle(receipt, self.revisions)

    def test_reject_unsafe_names(self):
        bundle = self.bundle("release")
        exports.write_receipt(self.root / "dist", self.revisions, bundle)
        receipt = self.root / "dist" / bundle[0] / "runtime.json"
        content = json.loads(receipt.read_text())
        content["files"] = {"../payload": "x"}
        receipt.write_text(json.dumps(content))
        with self.assertRaises(RuntimeError):
            exports.imported_bundle(receipt, self.revisions)

    def test_optional_metadata_survives_import(self):
        name, files, metadata = self.bundle("release")
        metadata.update(precision="single", modules=["gdscript"], build_options=["arch=x86_64"])
        exports.write_receipt(self.root / "dist", self.revisions, (name, files, metadata))
        imported = exports.imported_bundle(self.root / "dist" / name / "runtime.json", self.revisions)
        self.assertEqual(imported[2], metadata)


def thin_image(cpu, payload):
    return struct.pack("<IIII", 0xfeedfacf, cpu, 3, 2) + payload


class NativePackageTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def macos(self, architecture, cpu, configuration="both"):
        package = self.root / f"{architecture}.zip"
        with zipfile.ZipFile(package, "w") as archive:
            archive.writestr("macos_template.app/Contents/Info.plist", "plist")
            for mode in exports.MODES:
                archive.writestr(f"{exports.MACOS_BINARIES}godot_macos_{mode}.{architecture}",
                                 thin_image(cpu, f"{architecture} {mode}".encode()))
        return "macos.zip", {"macos.zip": package}, dict(platform="macos", architecture=architecture,
            configuration=configuration, hcsr_linkage="static", dependencies=[], modules=["common", architecture])

    def test_macos_universal_merge(self):
        intel, arm = self.macos("x86_64", 0x01000007), self.macos("arm64", 0x0100000c)
        self.assertEqual(exports.merge_macos([arm], self.root / "out.zip"), [arm])
        (name, files, metadata), = exports.merge_macos([intel, arm], self.root / "out.zip")
        self.assertEqual((metadata["architecture"], metadata["modules"]), ("arm64,x86_64", ["common"]))
        with zipfile.ZipFile(files[name]) as archive:
            self.assertEqual(sorted(path.rsplit("/", 1)[1] for path in archive.namelist()),
                             ["Info.plist", "godot_macos_debug.universal", "godot_macos_release.universal"])
            data = archive.read(exports.MACOS_BINARIES + "godot_macos_debug.universal")
        self.assertEqual(struct.unpack_from(">II", data), (0xcafebabe, 2))
        for index, expected in enumerate((b"x86_64 debug", b"arm64 debug")):
            _, _, offset, size, align = struct.unpack_from(">IIIII", data, 8 + index * 20)
            self.assertEqual(offset % (1 << align), 0)
            self.assertTrue(data[offset:offset + size].endswith(expected))

    def test_macos_merge_rejects_mismatches(self):
        arm = self.macos("arm64", 0x0100000c)
        with self.assertRaises(RuntimeError):
            exports.merge_macos([arm, arm], self.root / "out.zip")
        with self.assertRaises(RuntimeError):
            exports.merge_macos([arm, self.macos("x86_64", 0x01000007, "release")], self.root / "out.zip")

    def android(self, apk_abis, library_abis):
        output = self.root / "bin"
        output.mkdir(exist_ok=True)
        library = io.BytesIO()
        with zipfile.ZipFile(library, "w") as archive:
            for abi in library_abis:
                archive.writestr(f"jni/{abi}/libgodot_android.so", "engine")
        with zipfile.ZipFile(output / "android_source.zip", "w") as archive:
            for mode in exports.MODES:
                archive.writestr(f"libs/{mode}/godot-lib.template_{mode}.aar", library.getvalue())
        for mode in exports.MODES:
            with zipfile.ZipFile(output / f"android_{mode}.apk", "w") as archive:
                for abi in apk_abis:
                    archive.writestr(f"lib/{abi}/libgodot_android.so", "engine")

    def test_android_bundles_match_selected_abis(self):
        self.android(["arm64-v8a"], ["arm64-v8a"])
        bundles = list(exports.android_bundles(self.root, ("arm64",)))
        self.assertEqual([bundle[0] for bundle in bundles],
                         ["android_debug.apk", "android_release.apk", "android_source.zip"])
        self.assertEqual({bundle[2]["architecture"] for bundle in bundles}, {"arm64"})
        with self.assertRaises(RuntimeError):
            list(exports.android_bundles(self.root, ("arm32", "arm64")))

    def test_android_rejects_stale_engines(self):
        for apk, library in ((["arm64-v8a", "x86_64"], ["arm64-v8a"]), (["arm64-v8a"], ["arm64-v8a", "x86_64"])):
            self.android(apk, library)
            with self.assertRaisesRegex(RuntimeError, "x86_64"):
                list(exports.android_bundles(self.root, ("arm64",)))


class AndroidToolchainTests(unittest.TestCase):
    required = {"ndk": "29.0.1", "platform": "android-36", "build_tools": "36.1.0"}

    def test_sdk_contents(self):
        with tempfile.TemporaryDirectory() as directory:
            sdk = Path(directory)
            for path, text in (("platforms/android-36/android.jar", ""), ("build-tools/36.1.0/source.properties", "")):
                (sdk / path).parent.mkdir(parents=True)
                (sdk / path).write_text(text)
            environment = {"ANDROID_HOME": directory}
            # The directory alone is what a removed or partial installation leaves behind.
            (sdk / "ndk/29.0.1").mkdir(parents=True)
            with self.assertRaisesRegex(RuntimeError, "ndk;29.0.1"):
                android_toolchain.find_sdk(self.required, environment)
            (sdk / "ndk/29.0.1/source.properties").write_text("Pkg.Revision = 29.0.1")
            self.assertEqual(android_toolchain.find_sdk(self.required, environment), sdk)

    def test_java_prefers_the_supported_version(self):
        homes = {Path("new"): 25, Path("newer"): 21, Path("pinned"): 17}
        with patch.object(android_toolchain, "java_candidates", return_value=list(homes)), \
             patch.object(android_toolchain, "java_version", side_effect=homes.get):
            self.assertEqual(android_toolchain.find_java({}), Path("pinned"))
            homes.pop(Path("pinned")), homes.pop(Path("newer"))
            with patch.object(android_toolchain, "java_candidates", return_value=[Path("new")]):
                with self.assertRaisesRegex(RuntimeError, "JDK 17"):
                    android_toolchain.find_java({})

    def test_repository_requirements(self):
        found = android_toolchain.requirements(Path(__file__).resolve().parent.parent)
        self.assertRegex(found["ndk"], r"^\d+\.\d+\.\d+$")
        self.assertRegex(found["build_tools"], r"^\d+\.\d+\.\d+$")


if __name__ == "__main__":
    unittest.main()
