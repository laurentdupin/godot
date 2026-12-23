extends SceneTree

# Pages that omit end tags, replacing the body, missing elements, and
# generations that keep increasing when the whole document is replaced.

var view: HTMLView


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var arguments := OS.get_cmdline_user_args()
	view = HTMLView.new()
	view.backend_preference = HTMLView.BACKEND_D3D12 if arguments.has("--d3d12") else (
		HTMLView.BACKEND_VULKAN if arguments.has("--vulkan") else (
			HTMLView.BACKEND_GPU_AUTO if arguments.has("--opengl") else HTMLView.BACKEND_CPU))
	view.size = Vector2(200, 100)
	view.html = "<!doctype html><html><head><style>body{margin:0;background:#fff}#a{width:200px;height:100px;background:#f00}</style><body><div id='a'><p>one<p>two</div>"
	root.add_child(view)
	# Accepted before the first frame, so it is replayed when the scene exists.
	if view.set_body_inner_html("<div id='a'></div><input type='radio' name='g' id='r1' checked><input type='radio' name='g' id='r2'>") != OK:
		return _fail("The body could not be replaced before the first frame.")
	if not await _color_becomes(Color.RED):
		return _fail("A page without closing tags was not drawn.")
	# Like in a browser, elements left open are closed at the end of the fragment.
	if view.set_body_inner_html("<div id='a' style='background:#00f'><p>open") != OK:
		return _fail("A fragment with open elements was refused.")
	if not await _color_becomes(Color.BLUE):
		return _fail("A fragment with open elements was not drawn.")
	if view.set_body_inner_html("<div id='a'></div><input type='radio' name='g' id='r1' checked><input type='radio' name='g' id='r2'>") != OK:
		return _fail("The body could not be put back.")
	# Targets are looked up at once only when no replacement is waiting for its frame.
	await process_frame
	await RenderingServer.frame_post_draw
	if view.set_element_text("missing", "x") != ERR_DOES_NOT_EXIST:
		return _fail("A missing element was not reported.")
	if view.apply_element_mutations([{"operation": "set_checked", "id": "r2", "value": true}]) != OK:
		return _fail("A radio could not be checked.")
	for _pass in range(2):
		if view.get_form_control_state("r1").get("checked", true) or not view.get_form_control_state("r2").get("checked", false):
			return _fail("Checking a radio left another one of its group checked.")
		await process_frame
		await RenderingServer.frame_post_draw
	if view.set_body_inner_html("<div id='a' style='background:#0f0'></div><select id='s'><option id='x' value='1'>1</option><option id='y' value='2'>2</option></select>") != OK:
		return _fail("The body could not be replaced.")
	if not await _color_becomes(Color.GREEN):
		return _fail("The replaced body was not drawn.")
	if view.apply_element_mutations([{"operation": "set_value", "id": "s", "value": "2"}]) != OK:
		return _fail("A select value could not be set.")
	if int(view.get_form_control_state("s").get("selected_index", -1)) != 1 or not view.get_form_control_state("y").get("selected", false) or view.get_form_control_state("x").get("selected", true):
		return _fail("The select index or its options disagree with the new value.")
	await process_frame
	await RenderingServer.frame_post_draw
	var generation := view.get_generation()
	for color in ["#00f", "#f00", "#0f0"]:
		view.html = "<body style='margin:0'><div style='width:200px;height:100px;background:%s'>" % color
		if not await _color_becomes(Color(color)):
			return _fail("The replacing document %s was not drawn." % color)
		if view.get_generation() <= generation:
			return _fail("The generation went from %d to %d with a new document." % [generation, view.get_generation()])
		generation = view.get_generation()
	print("HCSR page replacement smoke passed. generation=%d" % generation)
	quit()


func _color_becomes(expected: Color) -> bool:
	for _frame in range(30):
		await process_frame
		await RenderingServer.frame_post_draw
		var image := root.get_texture().get_image()
		if image != null:
			var pixel := image.get_pixel(100, 80)
			if absf(pixel.r - expected.r) + absf(pixel.g - expected.g) + absf(pixel.b - expected.b) < 0.03:
				return true
	return false


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
