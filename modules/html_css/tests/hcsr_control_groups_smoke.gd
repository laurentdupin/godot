extends SceneTree

# Radio groups after their form or name changes, and select values without an
# option. Queued reads and the committed state must both match a browser.

const PAGE := """<!doctype html><body><form id='first'><input id='a' type='radio' name='mode' checked><input id='b' type='radio' name='mode'></form>
<form id='second'><input id='c' type='radio' name='mode' checked></form>
<div id='outside'><input id='d' type='radio' name='other' checked></div>
<select id='s'><option id='en' value='en' selected>English</option><option id='fr' value='fr'>French</option><option id='off' value='off' disabled>Off</option></select>
<select id='m' multiple><option id='m1' value='1' selected>1</option><option id='m2' value='2' selected>2</option></select>"""

var view: HTMLView


func _initialize() -> void:
	_run.call_deferred()
	create_timer(40).timeout.connect(func(): quit(2))


func _run() -> void:
	view = HTMLView.new()
	view.backend_preference = HTMLView.BACKEND_CPU
	view.size = Vector2(320, 200)
	root.add_child(view)
	var check := func(id: String) -> Dictionary: return {"operation": "set_checked", "id": id, "value": true}
	var attribute := func(id: String, name: String, value: String) -> Dictionary: return {"operation": "set_attribute", "id": id, "name": name, "value": value}
	var value := func(id: String, text: String) -> Dictionary: return {"operation": "set_value", "id": id, "value": text}
	var tests := [
		["another form, then checked", [attribute.call("b", "form", "second"), check.call("b")], "a b", null],
		["checked, then another form", [check.call("b"), attribute.call("b", "form", "second")], "b", null],
		["a checked radio changes form", [attribute.call("a", "form", "second")], "a", null],
		["another name, then checked", [attribute.call("b", "name", "other"), attribute.call("b", "form", ""), check.call("b")], "a b c", null],
		["a checked radio changes name", [attribute.call("a", "name", "x"), attribute.call("c", "name", "x"), attribute.call("c", "form", "first")], "c d", null],
		["the owning form loses its id", [attribute.call("d", "name", "mode"), attribute.call("d", "form", "second"), attribute.call("second", "id", "renamed")], "a d", null],
		["two in one batch", [check.call("b"), check.call("a"), check.call("b")], "b c d", null],
		["unknown value", [value.call("s", "de")], "", ["s", -1, ""]],
		["disabled option", [value.call("s", "off")], "off", ["s", 2, "off"]],
		["unknown, then known value", [value.call("s", "de"), value.call("s", "fr")], "fr", ["s", 1, "fr"]],
		["unknown value of a multiple select", [value.call("m", "9")], "", ["m", -1, ""]],
		["one value of a multiple select", [value.call("m", "2")], "m2", ["m", 1, "2"]],
	]
	for test in tests:
		# Assigning the same HTML again keeps the live page.
		view.html = PAGE + "<!--%s-->" % test[0]
		for _frame in range(3):
			await process_frame
		if view.apply_element_mutations(test[1]) != OK:
			return _fail("%s was rejected." % test[0])
		for moment in ["queued", "committed"]:
			var states := ["a", "b", "c", "d"]
			var key := "checked"
			if test[3] != null:
				key = "selected"
				states = ["en", "fr", "off"] if test[3][0] == "s" else ["m1", "m2"]
				var select := view.get_form_control_state(test[3][0])
				if select.get("selected_index") != test[3][1] or select.get("value") != test[3][2]:
					return _fail("%s, %s: the select reports %s." % [test[0], moment, select])
			var found := PackedStringArray()
			for id in states:
				if view.get_form_control_state(id).get(key, false):
					found.append(id)
			var expected: String = test[2]
			# Radio d keeps its own group unless a case moves it.
			if key == "checked" and test[0] in ["another form, then checked", "checked, then another form", "a checked radio changes form"]:
				expected += " d"
			if " ".join(found) != expected:
				return _fail("%s, %s: '%s' instead of '%s'." % [test[0], moment, " ".join(found), expected])
			await process_frame
			await process_frame
	print("HCSR control groups smoke passed. cases=%d" % tests.size())
	quit()


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
