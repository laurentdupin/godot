#!/usr/bin/env python3
"""Export a new, unrelated project with a finished portable editor and run the results.

python build_script/test_portable_editor.py --editor bin/godot.windows.editor.x86_64.exe [--gradle] [--wsl Ubuntu-22.04]

The editor is copied alone into an empty directory with its own settings, so nothing
installed on this computer can stand in for a missing runtime.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zipfile

import android_toolchain
import embedded_exports as exports

SCRIPT = '''extends Node
func _ready():
	var data := FileAccess.get_file_as_string("res://data.txt")
	print("PROBE:", JSON.stringify({"data": data, "debug": OS.is_debug_build(), "args": OS.get_cmdline_user_args(),
		"hash": Engine.get_version_info().hash, "html": ClassDB.class_exists("HTMLView"),
		"openxr": ClassDB.class_exists("OpenXRInterface"), "template": OS.has_feature("template")}))
	get_tree().quit(7)
'''
PROJECT = '''config_version=5
[application]
config/name="Unrelated Project"
run/main_scene="res://main.tscn"
[rendering]
textures/vram_compression/import_etc2_astc=true
textures/vram_compression/import_s3tc_bptc=true
'''
SCENE = '''[gd_scene load_steps=2 format=3]
[ext_resource type="Script" path="res://main.gd" id="1"]
[node name="Main" type="Node"]
script = ExtResource("1")
'''

PLUGIN = '''[plugin]
name="Export Window"
description=""
author=""
version="1"
script="plugin.gd"
'''
# Uses the export window like a person would.
WINDOW_SCRIPT = '''@tool
extends EditorPlugin

var dialog: Window

func _enter_tree() -> void:
	run.call_deferred()

func find(type: String) -> Array:
	return dialog.find_children("*", type, true, false)

func inspector() -> EditorInspector:
	return find("EditorInspector")[0]

func select(item: TreeItem) -> void:
	item.select(0)
	await get_tree().create_timer(0.3).timeout

func rows() -> Array:
	return find("EditorProperty").map(func(row): return str(row.get_edited_property())).filter(func(row): return row.contains("/"))

func edit(property: String, value: Variant) -> void:
	for row in find("EditorProperty"):
		if row.get_edited_property() == property:
			row.emit_changed(property, value)
			await get_tree().create_timer(0.3).timeout
			return
	print("MISSING:", property)

# Click along the row until the check box is hit.
func check(tree: Tree, item: TreeItem) -> void:
	var area := tree.get_item_area_rect(item, 0)
	for x in range(4, 80, 6):
		for pressed in [true, false]:
			var click := InputEventMouseButton.new()
			click.button_index = MOUSE_BUTTON_LEFT
			click.pressed = pressed
			click.position = tree.get_global_transform_with_canvas() * (area.position + Vector2(x, area.size.y / 2))
			click.global_position = click.position
			dialog.push_input(click, true)
		if item.is_checked(0):
			break
	await get_tree().create_timer(0.3).timeout

# Press the only export button and answer the question about the location.
func export_to(answer: String, path: String) -> Dictionary:
	var buttons := find("Button").filter(func(button): return button.text.begins_with("Export") and button.text.ends_with("...") and not button.text.contains("PCK"))
	var state := {"buttons": buttons.map(func(button): return [button.text, button.disabled])}
	if buttons.size() != 1 or buttons[0].disabled:
		return state
	buttons[0].pressed.emit()
	await get_tree().create_timer(0.3).timeout
	for file_dialog in find("EditorFileDialog"):
		if file_dialog.visible:
			state["asked"] = [file_dialog.file_mode, file_dialog.current_file]
			file_dialog.hide()
			file_dialog.emit_signal(answer, ProjectSettings.globalize_path("res://").path_join(path).simplify_path())
			await get_tree().create_timer(2.0).timeout
	# The report blocks the window until it is closed.
	for report in find("AcceptDialog"):
		if report.visible and report.title == "Project Export":
			state["report"] = true
			report.hide()
	return state

func run() -> void:
	while EditorInterface.get_resource_filesystem().is_scanning():
		await get_tree().process_frame
	await get_tree().create_timer(2.0).timeout
	for menu in get_tree().root.find_children("*", "PopupMenu", true, false):
		for i in menu.item_count:
			if menu.get_item_text(i).begins_with("Export") and menu.get_item_text(i).length() < 12:
				menu.id_pressed.emit(menu.get_item_id(i))
	dialog = get_tree().root.find_children("*", "ProjectExportDialog", true, false)[0]
	await get_tree().create_timer(0.5).timeout
	var tree: Tree = find("Tree")[0]
	var result := {}

	await select(tree.get_root().get_child(0))
	await edit("application/version", "3.1")
	await select(tree.get_root().get_child(0).get_child(0))
	result["differences"] = rows()
	inspector().property_toggled.emit("application/copyright", true)
	await get_tree().create_timer(0.3).timeout
	await edit("application/copyright", "Windows only")

	for title in ["Duplicate", "Delete"]:
		await select(tree.get_root().get_child(0))
		for button in find("Button"):
			if button.tooltip_text == title:
				button.pressed.emit()
				break
		await get_tree().create_timer(0.3).timeout
		if title == "Delete":
			for confirm in find("ConfirmationDialog"):
				if confirm.dialog_text.contains("all of its platforms"):
					confirm.get_ok_button().pressed.emit()
					break
		else:
			result["profiles"] = tree.get_root().get_child_count()
	await get_tree().create_timer(0.3).timeout

	await select(tree.get_root().get_child(0))
	for line in find("LineEdit"):
		if line.placeholder_text == "Optional":
			line.text_submitted.emit("Renamed")
			break
	await get_tree().create_timer(0.3).timeout
	var windows := tree.get_root().get_child(0).get_child(0)
	await select(windows)
	await check(tree, windows)
	result["checked"] = windows.is_checked(0)
	result["one"] = await export_to("file_selected", "../out/from window/App.exe")
	# A second platform makes the window ask for a folder. Duplicate the profile to get one this editor can export.
	await select(tree.get_root().get_child(0))
	for button in find("Button"):
		if button.tooltip_text == "Duplicate":
			button.pressed.emit()
			break
	await get_tree().create_timer(0.3).timeout
	await check(tree, tree.get_root().get_child(1).get_child(0))
	# Shared scripts appear on the page of every platform.
	await select(tree.get_root().get_child(0))
	var scripts := find("TextEdit").filter(func(edit): return edit.accessibility_name.begins_with("Run "))
	result["script fields"] = scripts.size()
	scripts[-2].text = "res://step.py before {path}"
	scripts[-2].text_changed.emit()
	scripts[-1].text = "res://step.py after {path}"
	scripts[-1].text_changed.emit()
	await get_tree().create_timer(0.3).timeout
	await select(tree.get_root().get_child(0).get_child(0))
	result["steps"] = find("TextEdit").filter(func(edit): return edit.accessibility_name.begins_with("Run ")).map(func(edit): return edit.text)
	result["several"] = await export_to("dir_selected", "../out/several")
	result["log"] = find("RichTextLabel").map(func(label): return label.get_parsed_text())
	print("WINDOW:", JSON.stringify(result))
	get_tree().quit()
'''


def engine_version():
    values = {}
    exec((Path(__file__).resolve().parent.parent / "version.py").read_text(encoding="utf-8"), values)
    return f"{values['major']}.{values['minor']}"


def read_index(editor):
    if editor.suffix == ".app":
        editor = editor / "Contents/Resources/export_runtimes.bin"
    with editor.open("rb") as stream:
        stream.seek(-exports.FOOTER.size, os.SEEK_END)
        size, magic = exports.FOOTER.unpack(stream.read())
        if magic != exports.MAGIC:
            raise SystemExit(f"{editor} has no built-in runtimes.")
        stream.seek(-exports.FOOTER.size - size, os.SEEK_END)
        return json.loads(stream.read(size))


class Workspace:
    def __init__(self, root, editor):
        self.root = root
        self.home = root / "editor"
        self.home.mkdir(parents=True)
        self.editor = self.home / editor.name
        if editor.suffix == ".app":
            shutil.copytree(editor, self.editor, symlinks=True)
            self.editor = self.editor / "Contents/MacOS/Godot"
        else:
            shutil.copy2(editor, self.editor)
        (self.home / "_sc_").touch()
        self.configure({})

    def configure(self, settings):
        """The tests read messages, so the editor must not follow the system language."""
        folder = self.home / "editor_data"
        folder.mkdir(exist_ok=True)
        text = '[gd_resource type="EditorSettings" format=3]\n[resource]\n'
        for key, value in {"interface/editor/localization/editor_language": "en", **settings}.items():
            text += f"{key} = {json.dumps(value)}\n"
        (folder / f"editor_settings-{engine_version()}.tres").write_text(text, encoding="utf-8")

    def project(self, name, presets):
        directory = self.root / name
        directory.mkdir()
        (directory / "project.godot").write_text(PROJECT, encoding="utf-8")
        (directory / "main.tscn").write_text(SCENE, encoding="utf-8")
        (directory / "main.gd").write_text(SCRIPT, encoding="utf-8")
        (directory / "data.txt").write_text("payload é", encoding="utf-8")
        text = ""
        for index, (preset, platform, options) in enumerate(presets):
            text += (f'[preset.{index}]\nname="{preset}"\nplatform="{platform}"\nrunnable=true\nexport_filter="all_resources"\n'
                     f'include_filter="*.txt"\nexclude_filter=""\nexport_path=""\n[preset.{index}.options]\n')
            text += "".join(f"{key}={json.dumps(value)}\n" for key, value in options.items())
        (directory / "export_presets.cfg").write_text(text, encoding="utf-8")
        return directory

    def export(self, project, preset, output, mode="release", timeout=300, environment=None):
        output.parent.mkdir(parents=True, exist_ok=True)
        result = subprocess.run([str(self.editor), "--headless", "--path", str(project), f"--export-{mode}", preset, str(output)],
                                capture_output=True, timeout=timeout, env={**os.environ, **(environment or {})})
        return result.returncode, (result.stdout + result.stderr).decode("utf-8", "replace")


# Records how it was started, then does what the test asks for.
STEP_SCRIPT = """import json, os, sys
from pathlib import Path
when, path = sys.argv[1], Path(sys.argv[2])
folder = Path(__file__).resolve().parent
with (folder / "calls.txt").open("a", encoding="utf-8") as stream:
    stream.write(json.dumps({"when": when, "arguments": sys.argv[2:], "exported": path.exists(),
        "environment": {key: value for key, value in os.environ.items() if key.startswith("GODOT_EXPORT_")}}) + "\\n")
print("SCRIPT", when, "ü", flush=True)
if when == "after":
    (path.parent / "added").mkdir()
    (path.parent / "added" / os.environ.get("TEST_FILE", "first.txt")).write_text(path.name)
if os.environ.get("TEST_FAIL") == when:
    sys.exit("This step failed on purpose")
"""

CANCEL_SCRIPT = """@tool
extends EditorPlugin

class Cancel extends EditorExportPlugin:
	func _get_name():
		return "Cancel"
	func _export_begin(_features, _debug, _path, _flags):
		get_export_platform().add_message(EditorExportPlatform.EXPORT_MESSAGE_ERROR, "Test", "Cancelled by a plugin")
		fail_export(ERR_UNCONFIGURED)

func _enter_tree():
	add_export_plugin(Cancel.new())
"""


class Skip(Exception):
    pass


def expect(condition, message):
    if not condition:
        raise AssertionError(message)


def probe(command, directory):
    result = subprocess.run(command, cwd=directory, capture_output=True, timeout=60)
    text = (result.stdout + result.stderr).decode("utf-8", "replace")
    line = next((line for line in text.splitlines() if line.startswith("PROBE:")), None)
    expect(line, f"No output from the exported project (exit {result.returncode}):\n{text[-1500:]}")
    expect(result.returncode == 7, f"Exit code {result.returncode} instead of 7")
    return json.loads(line[len("PROBE:"):])


def check_probe(data, index, mode, modules):
    expect(data["data"] == "payload é", "The project data is wrong")
    expect(data["hash"] == index["engine"], "The runtime comes from another revision")
    expect(data["debug"] == (mode == "debug") and data["template"], "The wrong configuration was exported")
    expect(data["html"] == ("html_css" in modules), "HCSR support differs from the metadata")
    expect(data["args"] == ["ünïcode"], f"Arguments were changed: {data['args']}")


class Tests:
    def __init__(self, root, editor, options):
        self.root, self.source, self.options = root, editor, options
        self.index = read_index(editor)
        self.workspace = Workspace(root / "main", editor)
        self.elsewhere = root / "elsewhere"
        self.elsewhere.mkdir()

    def names(self, platform):
        return [name for name, info in self.index["bundles"].items() if info["platform"] == platform and "upscaler" not in info]

    def skip(self, reason):
        raise Skip(reason)

    def preset_options(self, info):
        if info["platform"] != "macos":
            return {"binary_format/architecture": info["architecture"]}
        return {"binary_format/architecture": "universal" if "," in info["architecture"] else info["architecture"],
                "application/bundle_identifier": "org.godotengine.portable"}

    # Desktop targets of this host: export, then run from another directory.
    def native(self, platform, preset, extension):
        names = self.names(platform)
        if not names:
            self.skip(f"no {platform} runtime")

        def one(name):
            info = self.index["bundles"][name]
            mode = info["configuration"]
            project = self.workspace.project(f"{platform}-{mode} ü", [(preset, preset, {"binary_format/architecture": info["architecture"]})])
            output = self.root / f"out-{platform}-{mode} ü" / f"My App{extension or '.' + info['architecture']}"
            code, log = self.workspace.export(project, preset, output, mode)
            expect(code == 0 and output.is_file(), f"Export failed ({code}):\n{log[-3000:]}")
            for dependency in info["dependencies"]:
                expect((output.parent / dependency).is_file(), f"{dependency} was not exported")
            return output, info, mode

        with ThreadPoolExecutor() as pool:
            return list(pool.map(one, names))

    def test_windows(self):
        """Export and run every Windows runtime"""
        for output, info, mode in self.native("windows", "Windows Desktop", ".exe"):
            if sys.platform == "win32":
                check_probe(probe([str(output), "--headless", "--", "ünïcode"], self.elsewhere), self.index, mode, info["modules"])

    def test_upscalers(self):
        """Export upscalers only for the projects that need them"""
        bundles = {name: info for name, info in self.index["bundles"].items() if "upscaler" in info}
        if not bundles:
            self.skip("no upscalers")
        presets = {"windows": "Windows Desktop", "linux": "Linux"}
        modes = {"fsr4": 6, "dlss45": 7, "xess": 8}
        for platform in sorted({info["platform"] for info in bundles.values()}):
            runtime = next(iter(self.names(platform)), None) or self.skip(f"no {platform} runtime")
            mode = self.index["bundles"][runtime]["configuration"]
            available = {info["upscaler"]: set(info["dependencies"]) for info in bundles.values() if info["platform"] == platform}
            everything = set().union(*available.values())
            # Mode of the project, option of the preset, and what the export must have.
            cases = [(0, None, set()), (2, 0, set()), (0, 1, everything)]
            for upscaler, files in available.items():
                cases += [(modes[upscaler], None, files), (modes[upscaler], 2, set())]

            def one(case):
                number, (scaling, option, expected) = case
                options = {"binary_format/architecture": "x86_64"}
                if option is not None:
                    options["binary_format/export_upscalers"] = option
                project = self.workspace.project(f"upscalers-{platform}-{number}", [(presets[platform], presets[platform], options)])
                with (project / "project.godot").open("a", encoding="utf-8") as stream:
                    stream.write(f"\n[rendering]\nscaling_3d/mode={scaling}\n")
                output = self.root / f"out-upscalers-{platform}-{number}" / "game.exe"
                code, log = self.workspace.export(project, presets[platform], output, mode)
                expect(code == 0 and output.is_file(), f"Export failed ({code}):\n{log[-3000:]}")
                found = {path.name for path in output.parent.iterdir()} & everything
                expect(found == expected, f"Mode {scaling} with option {option} exported {sorted(found)} instead of {sorted(expected)}")
                for name in found:
                    digest = next(info["files"][name]["sha256"] for info in bundles.values() if name in info["files"])
                    expect(hashlib.sha256((output.parent / name).read_bytes()).hexdigest() == digest, f"{name} is damaged")

            with ThreadPoolExecutor(4) as pool:
                list(pool.map(one, enumerate(cases)))

    def test_linux(self):
        """Export and run every Linux runtime"""
        results = self.native("linux", "Linux", "")
        for output, info, mode in results:
            command = [str(output), "--headless", "--", "ünïcode"]
            directory = self.elsewhere
            if sys.platform == "win32":
                if not self.options.wsl:
                    self.skip("exported, but not run: pass --wsl DISTRIBUTION")
                path = "/mnt/" + output.drive[0].lower() + output.as_posix()[2:]
                command = ["wsl", "-d", self.options.wsl, "--cd", "/", "--", path, *command[1:]]
            check_probe(probe(command, directory), self.index, mode, info["modules"])

    def test_macos(self):
        """Export macOS apps, verify their signature and run them on a Mac"""
        info = self.index["bundles"].get("macos.zip") or self.skip("no macOS runtime")
        project = self.workspace.project("macos ü", [("macOS", "macOS", self.preset_options(info))])
        modes = ("debug", "release") if info["configuration"] == "both" else (info["configuration"],)
        for mode in modes:
            output = self.root / "macos-out ü" / mode / "My App.zip"
            code, log = self.workspace.export(project, "macOS", output, mode)
            expect(code == 0 and output.is_file(), f"Export failed:\n{log[-3000:]}")
            if sys.platform == "darwin":
                subprocess.run(["ditto", "-x", "-k", str(output), str(output.parent)], check=True)
                app = next(output.parent.glob("*.app"))
                subprocess.run(["codesign", "--verify", "--deep", "--strict", str(app)], check=True)
                binary = next((app / "Contents/MacOS").iterdir())
                check_probe(probe([str(binary), "--headless", "--", "ünïcode"], self.elsewhere), self.index, mode, info["modules"])
        if sys.platform != "darwin":
            self.skip("exported, but not run: needs a Mac")

    def test_export_window(self):
        """Share settings between platforms, then build from the window and by name"""
        if "windows_debug_x86_64.exe" not in self.index["bundles"] or "windows_release_x86_64.exe" not in self.index["bundles"]:
            self.skip("no Windows runtime")
        workspace = Workspace(self.root / "window", self.source)
        common = {"application/copyright": "Shared", "application/version": "2.0"}
        project = workspace.project("project", [
            ("App Windows", "Windows Desktop", {"application/file_version": "2.0.0.0", "application/product_version": "2.0.0.0",
                                                "application/copyright": "Shared", "application/file_description": "Only here"}),
            ("App macOS", "macOS", {**common, "application/short_version": "2.0"}),
            ("Custom", "Android", {"version/name": "9.9"})])
        folder = project / "addons/export_window"
        folder.mkdir(parents=True)
        (folder / "plugin.cfg").write_text(PLUGIN, encoding="utf-8")
        (folder / "plugin.gd").write_text(WINDOW_SCRIPT, encoding="utf-8")
        (project / "step.py").write_text(STEP_SCRIPT, encoding="utf-8")
        with (project / "project.godot").open("a", encoding="utf-8") as stream:
            stream.write('[editor_plugins]\nenabled=PackedStringArray("res://addons/export_window/plugin.cfg")\n')
        command = [str(workspace.editor), "--headless", "--editor", "--path", str(project)]
        try:
            result = subprocess.run(command, capture_output=True, timeout=60, env={**os.environ, "PYTHON": sys.executable})
            log = (result.stdout + result.stderr).decode("utf-8", "replace")
        except subprocess.TimeoutExpired as error:
            log = ((error.stdout or b"") + (error.stderr or b"")).decode("utf-8", "replace")
        line = next((line for line in log.splitlines() if line.startswith("WINDOW:")), None)
        expect(line, f"The window test did not finish:\n{log[-3000:]}")
        window = json.loads(line[len("WINDOW:"):])
        expect("MISSING:" not in log and "SCRIPT ERROR" not in log, f"The window test failed:\n{log[-3000:]}")
        expect(window["differences"] == ["application/file_description"], f"Wrong differences: {window['differences']}")
        expect(window["profiles"] == 2, "The profile was not duplicated")

        text = (project / "export_presets.cfg").read_text(encoding="utf-8")
        presets = [json.loads(line[len("name="):]) for line in text.splitlines() if line.startswith("name=")]
        # Deleting the first profile leaves the copy, which is duplicated once more. Profiles come first, then their platforms.
        expect(presets == ["Renamed", "Renamed 2"] + [f"{name} {system}" for name in ("Renamed", "Renamed 2") for system in ("Windows", "macOS", "Android")],
               f"Wrong names: {presets}")
        for setting in ('application/file_version="3.1.0.0"', 'application/short_version="3.1"', 'version/name="9.9"',
                        'application/copyright="Windows only"', 'application/copyright="Shared"'):
            expect(setting in text, f"{setting} was not saved:\n{text}")
        output = workspace.root / "out/from window/App.exe"
        expect(output.is_file() and window["one"]["buttons"] == [["Export...", False]], f"One platform was not exported: {window}")
        expect(window["one"]["asked"][0] == 4 and window["one"]["asked"][1].endswith(".exe"), f"No file was asked for: {window}")
        folders = sorted(path.parent.name for path in (workspace.root / "out/several").glob("*/App.exe"))
        expect(folders == sorted(name for name in presets if name.endswith("Windows")) and len(folders) == 2
               and window["several"]["asked"][0] == 2, f"Two platforms were not exported to their own folders: {window}")

        expect(window["script fields"] == 2 and window["steps"] == ["res://step.py before {path}", "res://step.py after {path}"],
               f"The page of the platform does not show the scripts: {window}")
        calls = [json.loads(line)["when"] for line in (project / "calls.txt").read_text(encoding="utf-8").splitlines()]
        expect(calls == ["before", "after"], f"The window did not run the scripts once: {calls}")

        output = workspace.root / "out/by name/App.exe"
        code, log = workspace.export(project, "Renamed Windows", output)
        expect(code == 0 and output.is_file(), f"The export by name failed:\n{log[-3000:]}")
        if sys.platform == "win32":
            check_probe(probe([str(output), "--headless", "--", "ünïcode"], self.elsewhere), self.index, "release",
                        self.index["bundles"]["windows_release_x86_64.exe"]["modules"])

    def small(self):
        """One quick export for tests of the packaging itself."""
        for platform, preset, extension in (("windows", "Windows Desktop", ".exe"), ("linux", "Linux", ""), ("macos", "macOS", ".zip")):
            for name in sorted(self.names(platform), reverse=True):
                info = dict(self.index["bundles"][name])
                if info["configuration"] == "both":
                    info["configuration"] = "release"
                return name, info, preset, extension or "." + info["architecture"]
        self.skip("no desktop runtime")

    def test_cache(self):
        """Export concurrently from an empty cache, then repair a damaged one"""
        name, info, preset, extension = self.small()
        workspace = Workspace(self.root / "cache", self.source)
        options = self.preset_options(info)
        projects = [workspace.project(f"project{i}", [(preset, preset, options)]) for i in range(8)]
        outputs = [self.root / "cache" / f"out{i}" / f"app{extension}" for i in range(8)]
        with ThreadPoolExecutor() as pool:
            results = list(pool.map(lambda pair: workspace.export(pair[0], preset, pair[1], info["configuration"]), zip(projects, outputs)))
        for (code, log), output in zip(results, outputs):
            expect(code == 0 and output.is_file(), f"Concurrent export failed:\n{log[-2000:]}")
        cached = [path for path in workspace.home.rglob(name) if path.is_file()]
        expect(len(cached) == 1, f"Expected one cached template, found {cached}")
        expect(not list(cached[0].parent.parent.glob("*.tmp*")), "Temporary files were left in the cache")
        reference = cached[0].read_bytes()
        cached[0].write_bytes(b"damaged")
        # An unused cache of an older editor goes away. A recent one stays.
        caches = cached[0].parent.parent.parent
        for digest, age in (("0" * 64, 90), ("1" * 64, 1)):
            (caches / digest).mkdir()
            (caches / digest / ".last_used").write_text(str(int(time.time()) - age * 86400))
        code, log = workspace.export(projects[0], preset, self.root / "cache/again" / f"app{extension}", info["configuration"])
        expect(code == 0 and cached[0].read_bytes() == reference, f"The damaged cache was not repaired:\n{log[-2000:]}")
        expect(not (caches / ("0" * 64)).exists() and (caches / ("1" * 64)).exists(), "Old caches were not pruned correctly")

    def test_variants(self):
        """Embed the PCK and export a ZIP archive"""
        name, info, preset, extension = self.small()
        base = self.preset_options(info)
        project = self.workspace.project("variants", [("Embedded", preset, dict(base, **{"binary_format/embed_pck": True})),
                                                      ("Zip", preset, base)])
        output = self.root / "variants" / f"app{extension}"
        code, log = self.workspace.export(project, "Embedded", output, info["configuration"])
        expect(code == 0 and not output.with_suffix(".pck").exists(), f"Embedding failed:\n{log[-2000:]}")
        if info["platform"] == {"win32": "windows", "linux": "linux"}.get(sys.platform):
            check_probe(probe([str(output), "--headless", "--", "ünïcode"], self.elsewhere), self.index, info["configuration"], info["modules"])
        archive = self.root / "variants/app.zip"
        code, log = self.workspace.export(project, "Zip", archive, info["configuration"])
        expect(code == 0, f"ZIP export failed:\n{log[-2000:]}")
        with zipfile.ZipFile(archive) as package:
            contents = {Path(path).name for path in package.namelist()}
        expect(set(info["dependencies"]) <= contents, f"The ZIP lacks dependencies: {contents}")

    def test_errors(self):
        """Ignore old custom template settings and report runtimes this editor does not contain"""
        name, info, preset, extension = self.small()
        presets = [("Override", preset, dict(self.preset_options(info), **{
                       "custom_template/debug": "missing", "custom_template/release": "missing"})),
                   ("Absent", preset, dict(self.preset_options(info), **{"binary_format/architecture": "x86_32"}))]
        project = self.workspace.project("errors", presets)
        output = self.root / "errors-out" / f"app{extension}"
        code, log = self.workspace.export(project, "Override", output, info["configuration"])
        expect(code == 0 and output.is_file(), f"An old custom template setting was not ignored:\n{log[-2000:]}")
        code, log = self.workspace.export(project, "Absent", self.root / "errors-out/absent" / f"app{extension}")
        expect(code != 0 and ("Built-in runtimes:" in log or "does not support x86_32" in log), f"Absent: exit {code}:\n{log[-2000:]}")

        # A plugin can cancel an export before anything is written.
        folder = project / "addons/cancel"
        folder.mkdir(parents=True)
        (folder / "plugin.cfg").write_text('[plugin]\nname="Cancel"\ndescription=""\nauthor=""\nversion="1"\nscript="plugin.gd"\n', encoding="utf-8")
        (folder / "plugin.gd").write_text(CANCEL_SCRIPT, encoding="utf-8")
        with (project / "project.godot").open("a", encoding="utf-8") as stream:
            stream.write('[editor_plugins]\nenabled=PackedStringArray("res://addons/cancel/plugin.cfg")\n')
        output = self.root / "errors-out/cancelled" / f"app{extension}"
        code, log = self.workspace.export(project, "Override", output, info["configuration"])
        expect(code != 0 and "Cancelled by a plugin" in log and not list(output.parent.iterdir()),
               f"The export was not cancelled: exit {code}:\n{log[-2000:]}")

    def test_steps(self):
        """Run scripts around an export, keep files unchanged and never damage the previous export"""
        name, info, preset, extension = self.small()
        workspace = Workspace(self.root / "steps", self.source)
        project = workspace.project("project ü", [("Steps", preset, self.preset_options(info))])
        (project / "tools").mkdir()
        (project / "tools/.gdignore").touch()
        (project / "tools/step.py").write_text(STEP_SCRIPT, encoding="utf-8")
        icon = '<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16"><!-- unchanged --></svg>'
        (project / "icon.svg").write_text(icon, encoding="utf-8")
        presets = project / "export_presets.cfg"
        settings = presets.read_text(encoding="utf-8")

        def configure(unchanged):
            presets.write_text(settings.replace('exclude_filter=""\n', f'exclude_filter=""\nunchanged_filter="{unchanged}"\n'
                'scripts_before="# A comment\n\nres://tools/step.py before {path} \\"two words\\" {mode}"\n'
                'scripts_after="res://tools/step.py after {path}\nres://tools/step.py last {path}"\n'), encoding="utf-8")

        configure("icon.svg")
        mode = info["configuration"]
        output = self.root / "steps/out ü" / f"app{extension}"
        environment = {"PYTHON": sys.executable}

        def export(**variables):
            (project / "tools/calls.txt").unlink(missing_ok=True)
            code, log = workspace.export(project, "Steps", output, mode, environment={**environment, **variables})
            calls = project / "tools/calls.txt"
            calls = [json.loads(line) for line in calls.read_text(encoding="utf-8").splitlines()] if calls.exists() else []
            left = [path.name for path in output.parent.iterdir() if path.name.startswith(".export")]
            expect(not left, f"Temporary folders were left: {left}\n{log[-2000:]}")
            return code, log, calls

        def contents():
            return {path.relative_to(output.parent).as_posix(): (path.stat().st_size, path.stat().st_mtime_ns)
                    for path in output.parent.rglob("*") if path.is_file()}

        # A failed first step writes nothing.
        code, log, calls = export(TEST_FAIL="before")
        expect(code != 0 and "This step failed on purpose" in log and not contents() and len(calls) == 1,
               f"The export did not stop: exit {code}, {contents()}\n{log[-2000:]}")

        code, log, calls = export()
        expect(code == 0 and output.is_file() and "SCRIPT before ü" in log, f"Export failed:\n{log[-3000:]}")
        expect([(call["when"], call["exported"]) for call in calls] == [("before", False), ("after", True), ("last", True)], f"Wrong steps: {calls}")
        expect(calls[0]["arguments"][1:] == ["two words", mode], f"Wrong arguments: {calls[0]}")
        expected = {"GODOT_EXPORT_PATH": calls[0]["arguments"][0], "GODOT_EXPORT_PRESET": "Steps", "GODOT_EXPORT_MODE": mode}
        expect(expected.items() <= calls[0]["environment"].items() and calls[0]["environment"]["GODOT_EXPORT_PLATFORM"], f"Wrong environment: {calls[0]}")
        first = contents()
        expect("added/first.txt" in first, f"The files of the scripts are missing: {first}")
        data = b"".join(path.read_bytes() for path in output.parent.glob("*.pck")) if extension != ".zip" else b""
        if extension == ".zip":
            with zipfile.ZipFile(output) as package:
                data = b"".join(package.read(path) for path in package.namelist() if path.endswith(".pck"))
        expect(icon.encode() in data, "The unchanged file is not in the package")

        # A failed last step keeps the previous export as it was.
        (output.parent / "mine.txt").write_text("mine")
        (output.parent / "added/mine.txt").write_text("mine")
        before = contents()
        code, log, calls = export(TEST_FAIL="last", TEST_FILE="second.txt")
        expect(code != 0 and len(calls) == 3 and contents() == before, f"The previous export changed: exit {code}, {contents()}\n{log[-2000:]}")

        # The next export removes only what the previous one made.
        code, log, calls = export(TEST_FILE="second.txt")
        expect(code == 0 and set(contents()) == set(before) - {"added/first.txt"} | {"added/second.txt"},
               f"Wrong files after the second export: {sorted(contents())}\n{log[-2000:]}")

        # A file that is in use must not leave half of an export.
        if sys.platform == "win32":
            before = contents()
            with next(output.parent.glob("*.pck")).open("rb"):
                code, log, calls = export(TEST_FILE="third.txt")
            expect(code != 0 and "may still be in use" in log and contents() == before,
                   f"A locked file damaged the export: exit {code}, {sorted(set(contents()) ^ set(before))}\n{log[-2000:]}")

        # Build tools can run the scripts themselves.
        code, log, calls = export(GODOT_SKIP_EXPORT_SCRIPTS="1")
        expect(code == 0 and not calls and not (output.parent / "added/second.txt").exists() and (output.parent / "added/mine.txt").is_file(),
               f"The scripts were not skipped: {calls}\n{log[-2000:]}")

        configure("icon.svg,missing.svg")
        before = contents()
        code, log, calls = export()
        expect(code != 0 and "missing.svg" in log and contents() == before, f"A missing file was not reported: exit {code}\n{log[-2000:]}")

    def test_signed_editor(self):
        """Find the runtimes in an editor that carries an Authenticode certificate table"""
        if sys.platform != "win32":
            self.skip("Windows only")
        name, info, preset, extension = self.small()
        workspace = Workspace(self.root / "signed", self.source)
        with workspace.editor.open("r+b") as stream:
            stream.seek(0, os.SEEK_END)
            offset = stream.tell()
            expect(offset % 8 == 0, "The overlay is not aligned for signing")
            stream.write(struct.pack("<IHH", 64, 0x0200, 2) + b"\0" * 56)
            stream.seek(0x3c)
            header = struct.unpack("<I", stream.read(4))[0]
            stream.seek(header + 24 + 112 + 4 * 8)
            stream.write(struct.pack("<II", offset, 64))
        project = workspace.project("project", [(preset, preset, {"binary_format/architecture": info["architecture"]})])
        code, log = workspace.export(project, preset, self.root / "signed/out" / f"app{extension}", info["configuration"])
        expect(code == 0, f"Export failed:\n{log[-2000:]}")

    def android(self, name):
        if name not in self.index["bundles"]:
            self.skip("no Android runtime")
        environment, _ = android_toolchain.environment(Path(__file__).resolve().parent.parent, dict(os.environ))
        workspace = Workspace(self.root / name, self.source)
        keystore = workspace.root / "debug.keystore"
        java = Path(environment["JAVA_HOME"])
        subprocess.run([str(java / "bin/keytool"), "-genkeypair", "-keystore", str(keystore), "-alias", "androiddebugkey",
                        "-storepass", "android", "-keypass", "android", "-dname", "CN=Test", "-keyalg", "RSA", "-validity", "30"],
                       check=True, capture_output=True)
        workspace.configure({"export/android/java_sdk_path": java.as_posix(),
                             "export/android/android_sdk_path": Path(environment["ANDROID_HOME"]).as_posix()})
        info = self.index["bundles"][name]
        enabled = info["architecture"].split(",")
        options = {f"architectures/{abi}": architecture in enabled for architecture, abi in
                   (("arm32", "armeabi-v7a"), ("arm64", "arm64-v8a"), ("x86_32", "x86"), ("x86_64", "x86_64"))}
        options.update({"package/unique_name": "org.example.unrelated", "keystore/debug": keystore.as_posix(),
                        "keystore/debug_user": "androiddebugkey", "keystore/debug_password": "android",
                        "keystore/release": keystore.as_posix(), "keystore/release_user": "androiddebugkey",
                        "keystore/release_password": "android"})
        return workspace, options, {android_toolchain.ABIS[architecture] for architecture in enabled}, environment

    def check_apk(self, apk, abis, environment):
        with zipfile.ZipFile(apk) as package:
            names = package.namelist()
        found = {path.split("/")[1] for path in names if path.startswith("lib/") and path.endswith("/libgodot_android.so")}
        expect(found == abis, f"{apk.name} contains {found}, expected {abis}")
        expect(any("main.gd" in path for path in names), "The project data is missing")
        tools = Path(environment["ANDROID_HOME"]) / "build-tools"
        latest = sorted(tools.iterdir())[-1]
        result = subprocess.run([str(latest / ("apksigner.bat" if sys.platform == "win32" else "apksigner")), "verify", str(apk)],
                                capture_output=True, env=environment)
        expect(result.returncode == 0, f"Invalid APK signature: {result.stderr.decode(errors='replace')}")
        if self.options.keep_apk:
            self.options.keep_apk.mkdir(parents=True, exist_ok=True)
            shutil.copy2(apk, self.options.keep_apk / apk.name)
        return names

    def test_android_apk(self):
        """Export debug and release APKs, and reject an ABI that is not built in"""
        workspace, options, abis, environment = self.android("android_release.apk")
        project = workspace.project("project", [("Android", "Android", options),
                                                ("Unsupported", "Android", dict(options, **{"architectures/x86_64": True}))])
        for mode in exports.MODES:
            apk = workspace.root / "out" / f"template-{mode}.apk"
            code, log = workspace.export(project, "Android", apk, mode)
            expect(code == 0 and apk.is_file(), f"APK export failed:\n{log[-3000:]}")
            self.check_apk(apk, abis, environment)
        code, log = workspace.export(project, "Unsupported", workspace.root / "out/unsupported.apk")
        expect(code != 0 and "does not support x86_64" in log, f"The missing ABI was not reported:\n{log[-2000:]}")

    def test_android_gradle(self):
        """Build an OpenXR project with Gradle from the built-in source archive"""
        if not self.options.gradle:
            self.skip("pass --gradle")
        workspace, options, abis, environment = self.android("android_source.zip")
        options.update({"gradle_build/use_gradle_build": True, "xr_features/xr_mode": 1})
        project = workspace.project("project", [("Android", "Android", options)])
        with (project / "project.godot").open("a", encoding="utf-8") as stream:
            stream.write("[xr]\nopenxr/enabled=true\nshaders/enabled=true\n")
        for mode in exports.MODES:
            apk = workspace.root / "out" / f"gradle-xr-{mode}.apk"
            command = [str(workspace.editor), "--headless", "--path", str(project), f"--export-{mode}", "Android", str(apk)]
            apk.parent.mkdir(exist_ok=True)
            result = subprocess.run(command, capture_output=True, timeout=900)
            log = (result.stdout + result.stderr).decode("utf-8", "replace")
            expect(result.returncode == 0 and apk.is_file(), f"Gradle export failed:\n{log[-4000:]}")
            names = self.check_apk(apk, abis, environment)
            for abi in abis:
                expect(f"lib/{abi}/libopenxr_loader.so" in names, "The OpenXR loader is missing")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--editor", type=Path, required=True)
    parser.add_argument("--only", nargs="*", help="Test names, such as windows or cache")
    parser.add_argument("--jobs", type=int, default=4, help="Tests to run at the same time")
    parser.add_argument("--gradle", action="store_true", help="Also run the Gradle export (downloads its dependencies)")
    parser.add_argument("--wsl", help="Run exported Linux projects in this WSL distribution")
    parser.add_argument("--keep-apk", type=Path, help="Copy the exported APKs here for device tests")
    options = parser.parse_args()
    failed = 0
    directory = tempfile.mkdtemp(prefix="godot-portable-")
    try:
        tests = Tests(Path(directory), options.editor.resolve(), options)
        names = [name[len("test_"):] for name in dir(tests) if name.startswith("test_")]
        names = [name for name in names if not options.only or name in options.only]

        def run(name):
            test = getattr(tests, "test_" + name)
            start = time.monotonic()
            try:
                test()
                status, detail = "PASS", ""
            except Skip as reason:
                status, detail = "SKIP", f" - {reason}"
            except Exception as error:
                status, detail = "FAIL", f"\n{type(error).__name__}: {error}"
            return status, f"{status} {name} ({time.monotonic() - start:.0f}s): {test.__doc__}{detail}"

        # Each test has its own project and output.
        with ThreadPoolExecutor(options.jobs) as pool:
            for status, line in pool.map(run, names):
                print(line, flush=True)
                failed += status == "FAIL"
    finally:
        shutil.rmtree(directory, ignore_errors=True)
    return 1 if failed else 0


if __name__ == "__main__":
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    raise SystemExit(main())
