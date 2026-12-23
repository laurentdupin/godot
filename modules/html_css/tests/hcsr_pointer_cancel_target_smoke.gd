extends SceneTree

# A cancelled press is reported once, to the element that was pressed, wherever
# the pointer went since. An element that was only hovered is left instead.

var events: Array = []


func _initialize() -> void:
	_run.call_deferred()
	create_timer(30).timeout.connect(func(): quit(2))


func _run() -> void:
	var arguments := OS.get_cmdline_user_args()
	root.size = Vector2i(400, 200)
	var view := HTMLView.new()
	view.backend_preference = HTMLView.BACKEND_D3D12 if arguments.has("--d3d12") else (
		HTMLView.BACKEND_VULKAN if arguments.has("--vulkan") else (
			HTMLView.BACKEND_GPU_AUTO if arguments.has("--opengl") else HTMLView.BACKEND_CPU))
	view.size = Vector2(400, 200)
	view.html = """<!doctype html><style>body{margin:0}button,input{position:absolute;width:80px;height:40px;margin:0}</style>
<body><button id='a' data-godot-action='a' style='left:0;top:0'>A</button>
<button id='b' data-godot-action='b' style='left:100px;top:0'>B</button>
<button id='off' disabled data-godot-action='off' style='left:200px;top:0'>Off</button>
<input id='slider' type='range' style='left:0;top:100px'>"""
	view.element_pointer_event.connect(func(phase: StringName, id: StringName, _action: StringName, button: int, _payload: Dictionary) -> void:
		if not id.is_empty():
			events.append([String(phase), String(id), button]))
	root.add_child(view)
	for _frame in range(3):
		await process_frame
	var a := Vector2(40, 20)
	var b := Vector2(140, 20)
	var empty := Vector2(350, 180)
	var slider := Vector2(40, 120)
	for test in [["a", a, a, ""], ["a", a, b, "b"], ["a", a, empty, ""], ["a", a, Vector2(240, 20), ""], ["slider", slider, b, "b"]]:
		for phase in ["cancel", "capture_loss"]:
			_motion(empty, 0)
			await process_frame
			_button(test[1], true)
			await process_frame
			_motion(test[2], MOUSE_BUTTON_MASK_LEFT)
			await process_frame
			events.clear()
			if phase == "cancel":
				view.cancel_pointer_interaction()
			else:
				view.hide()
			await process_frame
			view.show()
			await process_frame
			var expected: Array = [[phase, test[0], MOUSE_BUTTON_LEFT]]
			if test[3] != "":
				expected.append(["leave", test[3], MOUSE_BUTTON_NONE])
			if events != expected:
				push_error("Pressing %s, moving to %s, then %s reported %s instead of %s." % [test[0], test[2], phase, events, expected])
				quit(1)
				return
			events.clear()
			view.cancel_pointer_interaction()
			_button(test[2], false)
			await process_frame
			for event in events:
				if event[0] in ["up", "click", "cancel"]:
					push_error("A cancelled press was reported again: %s" % [events])
					quit(1)
					return
	print("HCSR pointer cancel target smoke passed.")
	quit()


func _button(position: Vector2, pressed: bool) -> void:
	var event := InputEventMouseButton.new()
	event.button_index = MOUSE_BUTTON_LEFT
	event.position = position
	event.global_position = position
	event.pressed = pressed
	root.push_input(event, true)


func _motion(position: Vector2, mask: int) -> void:
	var event := InputEventMouseMotion.new()
	event.position = position
	event.global_position = position
	event.button_mask = mask
	root.push_input(event, true)
