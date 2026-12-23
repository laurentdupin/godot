extends SceneTree

# The first frame drawn after a change shows all of it. Each case reads that
# frame back, checks known pixels, and compares it with the settled picture.

const STYLE := """<style>html,body{margin:0;background:#fff;font:20px sans-serif}
.box{position:absolute;left:20px;top:20px;width:60px;height:60px;background:#f00}
.moved{left:200px;background:#00f}
#row{display:flex}#row div,#grid div{height:40px}#grid{display:grid;grid-template-columns:auto 40px}
button{border:0;background:#0a0}button:disabled{background:#a0a}
#menu{display:none;position:absolute;left:40px;top:40px;width:120px;height:80px;background:#00f}
input[type=range]{width:200px;height:40px;margin:0}input[type=radio]{width:40px;height:40px;margin:0}</style>"""
const LINE := "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 30 20' width='30' height='20' preserveAspectRatio='none'><path d='M0 10H30' stroke='black' fill='none' stroke-width='4' vector-effect='non-scaling-stroke'/></svg>"

var view: HTMLView
var image: Image


func _initialize() -> void:
	_run.call_deferred()
	create_timer(80).timeout.connect(func(): quit(2))


func _run() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	root.size = Vector2i(400, 240)
	var backdrop := ColorRect.new()
	backdrop.size = Vector2(400, 240)
	backdrop.color = Color(0, 1, 0)
	root.add_child(backdrop)
	var svg := "data:image/svg+xml;base64," + Marshalls.utf8_to_base64(LINE)
	var red := Color.RED
	var blue := Color.BLUE
	var white := Color.WHITE
	var black := Color.BLACK
	# Name, body, operations, pixels expected at once.
	var cases := [
		["class", "<div id='a' class='box'></div>", [_attribute("a", "class", "box moved")], [[40, 40, white], [220, 40, blue]]],
		["inline style", "<div id='a' class='box'></div>", [_attribute("a", "style", "width:120px;height:20px;background:#00f")], [[130, 30, blue], [40, 60, white]]],
		["text", "<div id='row'><div id='a'>i</div><div style='width:40px;background:#f00'></div></div>", [{"operation": "set_text", "id": "a", "value": "Changed text"}], [[20, 35, white]]],
		["range value", "<input id='a' type='range' value='0'>", [_value("a", "100")], []],
		["radio group", "<input id='a' type='radio' name='g' checked><input id='b' type='radio' name='g'>", [{"operation": "set_checked", "id": "b", "value": true}], []],
		["select value", "<select id='a'><option value='1'>One</option><option value='2'>Two</option></select>", [_value("a", "2")], []],
		["select without a value", "<select id='a'><option value='1'>One</option><option value='2'>Two</option></select>", [_value("a", "missing")], []],
		["disabled button", "<button id='a' style='width:100px;height:60px'></button>", [_attribute("a", "disabled", "")], [[50, 30, Color("#a0a")]]],
		["popup opens", "<div class='box'></div><div id='menu'></div>", [_attribute("menu", "style", "display:block")], [[60, 60, blue], [30, 30, red]]],
		["popup closes", "<div class='box'></div><div id='menu' style='display:block'></div>", [_attribute("menu", "style", "")], [[60, 60, red], [140, 100, white]]],
		["body replaced", "<div class='box'>old</div>", [], [[40, 40, white], [220, 40, blue]]],
		["document replaced", "<div class='box'>old</div>", [], [[40, 40, white], [220, 40, blue]]],
		["grid child", "<div id='grid'><div id='a' style='width:40px;background:#f00'></div><div style='background:#00f'></div></div>", [_attribute("a", "style", "width:300px;background:#f00")], [[290, 20, red], [330, 20, white], [380, 20, blue]]],
		["SVG size", "<img id='a' src='%s' style='position:absolute;left:0;top:0;width:60px;height:40px'>" % svg, [_attribute("a", "style", "position:absolute;left:0;top:0;width:300px;height:160px")], [[150, 79, black], [150, 80, black], [150, 76, white], [150, 83, white]]],
		["SVG background size", "<div id='a' style='width:60px;height:40px;background:url(\"%s\") 0 0/100%% 100%%'></div>" % svg, [_attribute("a", "style", "width:300px;height:160px;background:url(\"%s\") 0 0/100%% 100%%" % svg)], [[150, 79, black], [150, 80, black], [150, 76, white], [150, 83, white]]],
	]
	view = HTMLView.new()
	view.size = Vector2(400, 240)
	view.backend_preference = HTMLView.BACKEND_GPU_AUTO
	root.add_child(view)
	for test in cases:
		if not await _check(test):
			return
	if not await _check_mouse_popup() or not await _check_backdrop():
		return
	print("HCSR first frame smoke passed. cases=%d" % (cases.size() + 3))
	quit()


func _attribute(id: String, name: String, value: String) -> Dictionary:
	return {"operation": "set_attribute", "id": id, "name": name, "value": value}


func _value(id: String, value: String) -> Dictionary:
	return {"operation": "set_value", "id": id, "value": value}


func _check(test: Array) -> bool:
	# Assigning the same HTML again keeps the live page.
	view.html = STYLE + "<body><!--%s-->" % test[0] + test[1]
	await _settle()
	var before := _read()
	await process_frame
	var host := Engine.get_process_frames()
	var error := OK
	if test[0] == "body replaced":
		error = view.set_body_inner_html("<div class='box moved'></div>")
	elif test[0] == "document replaced":
		view.html = STYLE + "<body><div class='box moved'></div>"
	else:
		error = view.apply_element_mutations(test[2])
	if error != OK:
		return _fail("%s was rejected." % test[0])
	return await _check_first(test[0], host, before, test[3])


func _check_first(name: String, host: int, before: Image, pixels: Array) -> bool:
	await RenderingServer.frame_post_draw
	var first := _read()
	var frame: Dictionary = view.get_frame_scheduler_diagnostics().frame_synchronization
	if frame.prepared_host_frame != host or frame.recorded_host_frame != host:
		return _fail("%s: changed in frame %d, prepared in %d and recorded in %d." % [name, host, frame.prepared_host_frame, frame.recorded_host_frame])
	if first.get_data() == before.get_data():
		return _fail("%s: the first frame still shows the old picture." % name)
	for pixel in pixels:
		var found := first.get_pixel(pixel[0], pixel[1])
		var wanted: Color = pixel[2]
		if absf(found.r - wanted.r) + absf(found.g - wanted.g) + absf(found.b - wanted.b) > 0.05:
			return _fail("%s: the first frame has %s at %d,%d instead of %s." % [name, found, pixel[0], pixel[1], wanted])
	await _settle()
	if first.get_data() != _read().get_data():
		first.save_png("user://first.png")
		_read().save_png("user://settled.png")
		return _fail("%s: the picture changed again after its first frame." % name)
	return true


# A press opens the list, and choosing closes it, each within its own frame.
func _check_mouse_popup() -> bool:
	view.html = STYLE + "<body><select id='a' style='width:200px;height:40px'><option value='1'>One</option><option value='2'>Two</option></select>"
	await _settle()
	for step in ["opened", "closed"]:
		var before := _read()
		await process_frame
		var host := Engine.get_process_frames()
		for pressed in [true, false]:
			var event := InputEventMouseButton.new()
			event.button_index = MOUSE_BUTTON_LEFT
			event.position = Vector2(60, 20 if step == "opened" else 100)
			event.global_position = event.position
			event.pressed = pressed
			root.push_input(event, true)
		if not await _check_first("list " + step, host, before, []):
			return false
	if view.get_form_control_state("a").get("value") != "2":
		return _fail("Choosing an option did not change the value.")
	return true


# The filtered area, its mask and the page move together.
func _check_backdrop() -> bool:
	view.backdrop_filter_enabled = true
	var document := HTMLDocument.new()
	document.background_color = Color.TRANSPARENT
	document.html = "<style>html,body{margin:0;background:transparent}#a{position:absolute;left:20px;top:20px;width:80px;height:80px;backdrop-filter:invert(1)}</style><div id='a'></div>"
	view.document = document
	await _settle()
	var before := _read()
	await process_frame
	var host := Engine.get_process_frames()
	view.set_element_attribute("a", "style", "left:200px")
	var green := Color(0, 1, 0)
	if not await _check_first("backdrop", host, before, [[60, 60, green], [240, 60, Color(1, 0, 1)], [320, 60, green]]):
		return false
	var mask := view.get_backdrop_filter_frame()
	if not mask.valid or mask.generation != mask.main_target_generation or mask.generation != view.get_generation():
		return _fail("The backdrop mask and the page have different generations: %s." % mask)
	return true


func _settle() -> void:
	for _frame in range(8):
		await process_frame
		await RenderingServer.frame_post_draw


func _read() -> Image:
	return root.get_texture().get_image()


func _fail(message: String) -> bool:
	push_error(message)
	quit(1)
	return false
