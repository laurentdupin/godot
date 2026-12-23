extends SceneTree

# A non-scaling stroke is as wide in a background, mask, border image or tile as
# in an image, on an output with several pixels per CSS pixel.

const SVG := "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 30 20' width='30' height='20' preserveAspectRatio='none'><path d='M0 10H30' stroke='black' fill='none' stroke-width='2' vector-effect='non-scaling-stroke'/></svg>"


func _initialize() -> void:
	_run.call_deferred()
	create_timer(30).timeout.connect(func(): quit(2))


func _run() -> void:
	var url := "url(\"data:image/svg+xml;base64," + Marshalls.utf8_to_base64(SVG) + "\")"
	for density in [1, 2, 3]:
		var view := HTMLView.new()
		view.backend_preference = HTMLView.BACKEND_GPU_AUTO
		view.viewport_size_mode = HTMLView.VIEWPORT_SIZE_FIXED
		view.fixed_viewport_size = Vector2i(250, 40)
		view.fixed_viewport_device_scale_factor = density
		view.size = Vector2(250, 40) * density
		view.html = "<style>body{margin:0;background:#fff}div{position:absolute;top:0;width:40px;height:40px}</style><body>" \
			+ "<div style='background:%s 0 0/40px 40px'></div>" % url.replace("\"", "") \
			+ "<div style='left:50px;background:#000;mask:%s 0 0/40px 40px'></div>" % url.replace("\"", "") \
			+ "<div style='left:100px;background:%s 0 0/40px 17px space'></div>" % url.replace("\"", "") \
			+ "<img src='%s' style='position:absolute;left:150px;top:0;width:40px;height:40px'>" % url.trim_prefix("url(\"").trim_suffix("\")")
		root.size = Vector2i(750, 120)
		root.add_child(view)
		for _frame in range(12):
			await process_frame
			await RenderingServer.frame_post_draw
		var image := view.get_texture().get_image()
		if image.get_size() != Vector2i(250, 40) * density:
			return _fail("The output is %s at density %d." % [image.get_size(), density])
		for test in [["background", 20, 1], ["mask", 70, 1], ["spaced tiles", 120, 2], ["image", 170, 1]]:
			var ink := 0.0
			for y in image.get_height():
				ink += 1.0 - image.get_pixel(test[1] * density, y).r
			ink /= density
			if absf(ink - 2.0 * test[2]) > 0.12 * test[2]:
				return _fail("A 2px %s stroke covers %.2f CSS pixels at density %d instead of %d." % [test[0], ink, density, 2 * test[2]])
		view.free()
	print("HCSR dense SVG stroke smoke passed.")
	quit()


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
