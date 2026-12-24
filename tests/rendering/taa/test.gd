extends Node
# Checks that TAA only uses images in the way they were created, and that moving objects keep their brightness.
# Needs the Vulkan validation layers:
#     godot --path tests/rendering/taa --rendering-driver vulkan --gpu-validation
# The exit code is the number of failed tests.


class ErrorCounter extends Logger:
	var mutex := Mutex.new()
	var wrong_formats := 0

	func _log_error(_function: String, _file: String, _line: int, code: String, rationale: String, _editor_notify: bool, _error_type: int, _script_backtraces: Array[ScriptBacktrace]) -> void:
		if (code + rationale).contains("the storage image descriptor"):
			mutex.lock()
			wrong_formats += 1
			mutex.unlock()


func _ready() -> void:
	var errors := ErrorCounter.new()
	OS.add_logger(errors)
	var viewport := SubViewport.new()
	viewport.size = Vector2i(128, 128)
	viewport.use_hdr_2d = true
	viewport.own_world_3d = true
	viewport.use_taa = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(viewport)
	var camera := Camera3D.new()
	camera.position = Vector3(0, 0, 4)
	viewport.add_child(camera)
	var box := MeshInstance3D.new()
	box.mesh = BoxMesh.new()
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = Color.WHITE
	box.material_override = material
	viewport.add_child(box)

	for i in 40:
		box.position.x = sin(i * 0.3)
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	var center := Vector2i(camera.unproject_position(box.position))
	var brightness := viewport.get_texture().get_image().get_pixelv(center).r

	var failures := 0
	if errors.wrong_formats > 0:
		failures += 1
	print("%s: %d images with the wrong format" % ["PASS" if errors.wrong_formats == 0 else "FAIL", errors.wrong_formats])
	if absf(brightness - 1.0) > 0.02:
		failures += 1
	print("%s: Brightness of a moving box is %.3f" % ["PASS" if absf(brightness - 1.0) <= 0.02 else "FAIL", brightness])
	OS.remove_logger(errors)
	get_tree().quit(failures)
