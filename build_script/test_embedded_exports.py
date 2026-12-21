import hashlib
import json
from pathlib import Path
import tempfile
import unittest
import zlib

import embedded_exports as exports


class PortableEditorTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.editor = self.root / "editor"
        self.editor.write_bytes(b"editor")
        self.target = self.root / "portable"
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
        exports.pack(self.editor, self.target, self.revisions, bundles)
        data = self.target.read_bytes()
        self.assertTrue(data.startswith(self.editor.read_bytes()))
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
        self.target.write_bytes(b"old")
        bundle = self.bundle("debug")
        with self.assertRaises(RuntimeError):
            exports.pack(self.editor, self.target, self.revisions, [bundle, bundle])
        self.assertEqual(self.target.read_bytes(), b"old")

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
