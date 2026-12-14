extends SceneTree

# Read back the very first canvas frame after each edit. No settling between edits.
func _initialize() -> void:
	_run.call_deferred()
	create_timer(30).timeout.connect(func(): quit(2))

func _run() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	DisplayServer.window_set_size(Vector2i(640, 360))
	var view := HTMLView.new()
	view.size = Vector2(640, 360)
	view.logical_size = Vector2i(640, 360)
	view.viewport_size_mode = HTMLView.VIEWPORT_SIZE_FIXED
	view.backend_preference = HTMLView.BACKEND_GPU_AUTO
	var html := """<style>html,body{margin:0;background:#000}
		div{position:absolute;width:12px;height:12px;background:#888}
		#target{left:16px;top:8px;background:#f00;transform:translateX(0px)}
		#target.shift{background:#00f;transform:translateX(32px)}</style>"""
	for index in 512:
		html += "<div style='left:%dpx;top:%dpx'></div>" % [index % 32 * 16, 48 + floori(index / 32.0) * 16]
	view.html = html + "<div id='target'></div>"
	root.add_child(view)
	for frame in 8:
		await process_frame
		await RenderingServer.frame_post_draw
	var reference := {}
	for step in 16:
		await process_frame
		var shifted := step % 2 == 0
		var host := Engine.get_process_frames()
		if view.set_element_attribute("target", "class", "shift" if shifted else "base") != OK:
			push_error("Mutation rejected")
			quit(1)
			return
		await RenderingServer.frame_post_draw
		var diag: Dictionary = view.get_frame_scheduler_diagnostics().frame_synchronization
		var image := root.get_texture().get_image()
		var left := image.get_pixel(22, 14)
		var right := image.get_pixel(54, 14)
		var correct := right.b > 0.95 and left.r < 0.05 if shifted else left.r > 0.95 and right.b < 0.05
		if not correct or diag.prepared_host_frame != host or diag.recorded_host_frame != host:
			push_error("Step %d expected host %d, prepared %d recorded %d, pixels %s %s" % [step, host, diag.prepared_host_frame, diag.recorded_host_frame, left, right])
			quit(1)
			return
		var pixels := image.get_data()
		if reference.has(shifted) and reference[shifted] != pixels:
			push_error("Canvas changed on repeated state at step %d" % step)
			quit(1)
			return
		reference[shifted] = pixels
	print("HCSR_SAME_FRAME_APPEARANCE_OK frames=16")
	quit()
