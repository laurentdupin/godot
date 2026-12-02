#!/usr/bin/env python3
"""Check HTML/CSS files as editor assets: resource types, FileSystem types, saving, and syntax highlighting."""
import argparse
from pathlib import Path
import subprocess
import tempfile

SITE_CSS = """/* start of a
   still comment */ body {
  color: #fff;
  margin: 4px !important; background: url("a.png");
}
.box > p:hover, #main { }
@media (min-width: 600px) {
  p { margin: 0; }
}
"""

UI_HTML = """<!DOCTYPE html>
<html><head><style>
  .title { color: blue; }
</style></head>
<body><!-- a
  comment --><div class="box" style="color: red">Hi &amp; bye</div>
</body></html>
"""

PLUGIN = r'''@tool
extends EditorPlugin

func _enter_tree():
	run_test.call_deferred()

func fail(message):
	push_error("HTML_CSS_ASSETS_FAILED: " + message)
	get_tree().quit(1)
	return false

func setting(name):
	return EditorInterface.get_editor_settings().get_setting("text_editor/theme/highlighting/" + name)

func color_at(map: Dictionary, column: int):
	var best := -1
	for key in map.keys():
		if key <= column and key > best:
			best = key
	return map[best]["color"] if best >= 0 else null

func open_code(path: String):
	EditorInterface.edit_resource(load(path))
	for frame in range(10):
		await get_tree().process_frame
	var editor = EditorInterface.get_script_editor().get_current_editor()
	return editor.get_base_editor() if editor else null

func expect_color(code, line: int, needle: String, color_name: String, label: String) -> bool:
	var column: int = code.get_line(line).find(needle)
	if column < 0:
		return fail("%s: '%s' not found on line %d" % [label, needle, line])
	var actual = color_at(code.syntax_highlighter.get_line_syntax_highlighting(line), column)
	if actual != setting(color_name):
		return fail("%s: line %d column %d is %s, expected %s" % [label, line, column, actual, color_name])
	return true

func expect_highlighter(code, expected: String) -> bool:
	var actual = code.syntax_highlighter.get_class() if code and code.syntax_highlighter else "none"
	return true if actual == expected else fail("highlighter is %s, expected %s" % [actual, expected])

func run_test():
	for frame in range(30):
		await get_tree().process_frame
	var html = load("res://ui.html")
	if not (html is HTMLFile) or not html.get_text().begins_with("<!DOCTYPE"):
		return fail("ui.html did not load as an HTMLFile")
	if not (load("res://site.css") is CSSFile):
		return fail("site.css did not load as a CSSFile")
	var fs = EditorInterface.get_resource_filesystem()
	if fs.get_file_type("res://ui.html") != "HTMLFile" or fs.get_file_type("res://site.css") != "CSSFile":
		return fail("FileSystem types are %s and %s" % [fs.get_file_type("res://ui.html"), fs.get_file_type("res://site.css")])
	var copy := CSSFile.new()
	copy.set_text("p { color: red; }\n")
	if ResourceSaver.save(copy, "res://copy.css") != OK or FileAccess.get_file_as_string("res://copy.css") != "p { color: red; }\n":
		return fail("ResourceSaver did not write the CSSFile")
	if FileAccess.file_exists("res://ui.html.uid") or FileAccess.file_exists("res://site.css.uid"):
		return fail("uid side files were created")

	var code = await open_code("res://site.css")
	if not expect_highlighter(code, "EditorCSSSyntaxHighlighter"):
		return
	var checks := [
		[0, "/*", "comment_color", "comment start"],
		[1, "still", "comment_color", "comment on the next line"],
		[1, "body", "keyword_color", "selector after a comment"],
		[2, "color", "member_variable_color", "property"],
		[2, "#fff", "number_color", "hex color"],
		[3, "4px", "number_color", "length"],
		[3, "!important", "control_flow_keyword_color", "!important"],
		[3, "url", "function_color", "function"],
		[3, "\"a.png\"", "string_color", "string"],
		[5, ".box", "engine_type_color", "class selector"],
		[5, ":hover", "function_color", "pseudo-class"],
		[5, "#main", "user_type_color", "id selector"],
		[6, "@media", "control_flow_keyword_color", "at-rule"],
		[7, "p", "keyword_color", "selector inside @media"],
		[7, "margin", "member_variable_color", "property inside @media"],
	]
	for check in checks:
		if not expect_color(code, check[0], check[1], check[2], "CSS " + check[3]):
			return

	code = await open_code("res://ui.html")
	if not expect_highlighter(code, "EditorHTMLSyntaxHighlighter"):
		return
	checks = [
		[0, "<!DOCTYPE", "control_flow_keyword_color", "doctype"],
		[1, "html", "keyword_color", "tag name"],
		[1, "style", "keyword_color", "style tag"],
		[2, ".title", "engine_type_color", "CSS class in <style>"],
		[2, "color", "member_variable_color", "CSS property in <style>"],
		[2, "blue", "base_type_color", "CSS value in <style>"],
		[3, "style", "keyword_color", "closing style tag"],
		[4, "<!--", "comment_color", "comment start"],
		[5, "comment", "comment_color", "comment on the next line"],
		[5, "div", "keyword_color", "tag after a comment"],
		[5, "class", "member_variable_color", "attribute name"],
		[5, "\"box\"", "string_color", "attribute value"],
		[5, "color", "member_variable_color", "CSS property in a style attribute"],
		[5, "red", "base_type_color", "CSS value in a style attribute"],
		[5, "Hi", "text_color", "text"],
		[5, "&amp;", "number_color", "entity"],
	]
	for check in checks:
		if not expect_color(code, check[0], check[1], check[2], "HTML " + check[3]):
			return
	print("HTML_CSS_ASSETS_OK")
	get_tree().quit(0)
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--godot", required=True, type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="html-css-assets-") as folder:
        root = Path(folder)
        addon = root / "addons/test"
        addon.mkdir(parents=True)
        (addon / "plugin.gd").write_text(PLUGIN, encoding="utf-8")
        (addon / "plugin.cfg").write_text('[plugin]\nname="HTML CSS Assets Test"\ndescription=""\nauthor=""\nversion="1"\nscript="plugin.gd"\n', encoding="utf-8")
        (root / "project.godot").write_text('config_version=5\n[application]\nconfig/name="HTML CSS Assets Test"\n[editor_plugins]\nenabled=PackedStringArray("res://addons/test/plugin.cfg")\n[rendering]\nrenderer/rendering_method="gl_compatibility"\n', encoding="utf-8")
        (root / "ui.html").write_text(UI_HTML, encoding="utf-8")
        (root / "site.css").write_text(SITE_CSS, encoding="utf-8")
        result = subprocess.run([str(args.godot.resolve()), "--headless", "--editor", "--path", str(root), "--quit-after", "600"],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", timeout=180)
        print(result.stdout)
        print("Editor exit code:", result.returncode)
        if result.returncode or "HTML_CSS_ASSETS_OK" not in result.stdout or "SCRIPT ERROR:" in result.stdout:
            raise SystemExit(1)


if __name__ == "__main__":
    main()
