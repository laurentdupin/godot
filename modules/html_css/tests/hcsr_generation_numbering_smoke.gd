extends SceneTree

# The generation announced by frame_queued is the one frame_activated reports,
# whatever mix of unchanged frames and input came before, and it never goes back.

var queued: Array[int] = []
var activated: Array[int] = []
var view: HTMLView


func _initialize() -> void:
	_run.call_deferred()
	create_timer(40).timeout.connect(func(): quit(2))


func _run() -> void:
	var arguments := OS.get_cmdline_user_args()
	view = HTMLView.new()
	view.backend_preference = HTMLView.BACKEND_D3D12 if arguments.has("--d3d12") else (
		HTMLView.BACKEND_VULKAN if arguments.has("--vulkan") else (
			HTMLView.BACKEND_GPU_AUTO if arguments.has("--opengl") else HTMLView.BACKEND_CPU))
	view.size = Vector2(320, 100)
	view.frame_queued.connect(func(generation: int) -> void: queued.append(generation))
	view.frame_activated.connect(func(generation: int) -> void: activated.append(generation))
	root.add_child(view)
	for page in range(3):
		var last: int = activated[-1] if not activated.is_empty() else 0
		view.html = _page(page)
		if not await _settle("loading page %d" % page):
			return
		if activated[-1] <= last:
			return _fail("Page %d was activated as %d after %d." % [page, activated[-1], last])
		# Requests that change nothing.
		for _step in range(4):
			view.apply_element_mutations([{"operation": "set_attribute", "id": "a", "name": "class", "value": "same"}])
			if not await _settle("an unchanged frame"):
				return
		# Several changes within one frame.
		for step in range(30):
			var event := InputEventMouseMotion.new()
			event.position = Vector2(20 if step % 2 == 0 else 180, 20)
			event.global_position = event.position
			root.push_input(event, true)
		if not await _settle("several input events"):
			return
		var before := view.get_generation()
		view.set_element_attribute("a", "style", "background:#0f0")
		if not await _settle("a mutation"):
			return
		if view.get_generation() <= before:
			return _fail("A visible change kept generation %d." % before)
	print("HCSR generation numbering smoke passed. frames=%d" % activated.size())
	quit()


func _page(index: int) -> String:
	return "<style>body{margin:0}div{position:absolute;top:0;width:100px;height:60px;background:#f00}div:hover{background:#00f}</style><div id='a' class='same'></div><div id='b' style='left:150px'>%d</div>" % index


func _settle(reason: String) -> bool:
	for _frame in range(3):
		await process_frame
		await RenderingServer.frame_post_draw
	await process_frame
	if queued != activated or view.get_queued_generation() != view.get_generation():
		_fail("After %s, queued %s but activated %s." % [reason, queued, activated])
		return false
	for index in range(1, activated.size()):
		if activated[index] <= activated[index - 1]:
			_fail("After %s, generations went back: %s." % [reason, activated])
			return false
	return true


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
