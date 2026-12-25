# Compares each temporal upscaler with a supersampled picture. The ones that this device doesn't support use FSR 2, so they are tested too.
#
#     godot --path tests/rendering/upscalers --rendering-driver vulkan --gpu-validation [-- fsr2 fsr4 dlss45 xess]
# The exit code is the number of failed tests.
extends Node

const SIZE := 512
const SPEED := 0.02 # Per frame.

var viewport: SubViewport
var camera: Camera3D
var failures := 0
var validation := ValidationLogger.new()
var inspector := OutputInspector.new()


# Counts the errors about the images of the engine. The SDKs have errors about their own images.
class ValidationLogger extends Logger:
	var errors := 0

	func _log_error(_function: String, _file: String, _line: int, code: String, rationale: String, _editor_notify: bool, _error_type: int, _script_backtraces: Array[ScriptBacktrace]) -> void:
		var text := code + rationale
		if "VALIDATION" in text and "RenderBuffer" in text:
			errors += 1


# Gets how the picture that the upscaler writes can be used.
class OutputInspector extends CompositorEffect:
	var usage := 0

	func _render_callback(_type: int, data: RenderData) -> void:
		var buffers: RenderSceneBuffersRD = data.get_render_scene_buffers()
		if buffers.has_texture("render_buffers", "color_upscaled"):
			usage = buffers.get_texture_format("render_buffers", "color_upscaled").usage_bits


func _ready() -> void:
	OS.add_logger(validation)
	inspector.effect_callback_type = CompositorEffect.EFFECT_CALLBACK_TYPE_POST_TRANSPARENT
	viewport = SubViewport.new()
	viewport.size = Vector2i(SIZE, SIZE)
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	viewport.use_hdr_2d = true
	add_child(viewport)
	make_scene()

	viewport.msaa_3d = Viewport.MSAA_8X
	viewport.scaling_3d_mode = Viewport.SCALING_3D_MODE_BILINEAR
	viewport.scaling_3d_scale = 2.0
	var reference := await capture(4, 0.0)
	viewport.msaa_3d = Viewport.MSAA_DISABLED

	var modes := { "fsr2": Viewport.SCALING_3D_MODE_FSR2, "fsr4": Viewport.SCALING_3D_MODE_FSR4, "dlss45": Viewport.SCALING_3D_MODE_DLSS45, "xess": Viewport.SCALING_3D_MODE_XESS }
	var names := OS.get_cmdline_user_args()
	for scale: float in [0.5, 0.6667, 1.0]:
		viewport.scaling_3d_mode = Viewport.SCALING_3D_MODE_BILINEAR
		viewport.scaling_3d_scale = scale
		var baseline := error(await capture(4, 0.0), reference)
		for mode: String in modes:
			if not names.is_empty() and not mode in names:
				continue
			viewport.scaling_3d_scale = scale
			viewport.scaling_3d_mode = modes[mode]
			var still := await capture(100, 0.0)
			check("Error of %s at scale %.2f compared to bilinear" % [mode, scale], error(still, reference) / baseline, 0.0, 1.0)
			# The camera is offset by a part of a pixel in each frame. That must not be visible.
			check("Flicker of %s at scale %.2f" % [mode, scale], error(await capture(1, 0.0), still) / baseline, 0.0, 0.35)
			check("Error of %s at scale %.2f compared to bilinear, moving" % [mode, scale], error(await capture(60, SPEED), reference) / baseline, 0.0, 1.0)

	for mode: String in modes:
		if names.is_empty() or mode in names:
			viewport.scaling_3d_mode = modes[mode]
			await check_changes(mode)

	print("UPSCALER TEST: ", "PASSED" if failures == 0 else "%d FAILED" % failures)
	get_tree().quit(failures)


func check_changes(mode: String) -> void:
	await capture(4, 0.0)
	validation.errors = 0
	# Skipped frames reset the history.
	viewport.render_target_update_mode = SubViewport.UPDATE_DISABLED
	await capture(3, 0.0)
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	await capture(4, 0.0)
	# A window that is resized gets a new size in each frame.
	var slowest := 0
	for i in 8:
		viewport.size.x = SIZE - i - 1
		var start := Time.get_ticks_msec()
		await capture_frames(2, 0.0)
		slowest = maxi(slowest, Time.get_ticks_msec() - start)
	viewport.size.x = SIZE
	check("Milliseconds to resize %s" % mode, slowest, 0, 450)
	check("Validation errors of %s" % mode, validation.errors, 0, 0)
	# DLSS sometimes clears its output, too rarely to wait for the validation error.
	var clearable := inspector.usage & RenderingDevice.TEXTURE_USAGE_CAN_COPY_TO_BIT
	check("Output of %s can be cleared" % mode, 1 if clearable else 0, 1, 1)


func make_scene() -> void:
	var environment := Environment.new()
	environment.background_mode = Environment.BG_COLOR
	environment.background_color = Color(0.2, 0.3, 0.5)
	camera = Camera3D.new()
	camera.environment = environment
	camera.position = Vector3(0, 0, 6)
	camera.compositor = Compositor.new()
	camera.compositor.compositor_effects = [inspector]
	viewport.add_child(camera)
	var random := RandomNumberGenerator.new()
	random.seed = 1
	for i in 250:
		var bar := MeshInstance3D.new()
		var mesh := BoxMesh.new()
		mesh.size = Vector3(random.randf_range(0.02, 0.08), random.randf_range(0.5, 2.5), 0.02)
		bar.mesh = mesh
		bar.position = Vector3(random.randf_range(-6, 6), random.randf_range(-3.5, 3.5), random.randf_range(-3, 1))
		bar.rotation.z = random.randf_range(0, PI)
		var material := StandardMaterial3D.new()
		material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		material.albedo_color = Color.from_hsv(random.randf(), 0.6, random.randf_range(0.1, 1.0))
		bar.material_override = material
		viewport.add_child(bar)


# The camera always ends at the same position.
func capture_frames(frames: int, speed: float) -> void:
	for i in frames:
		var left := frames - 1 - i
		camera.position.x = -speed * left
		camera.position.y = -speed * 0.7 * left
		await RenderingServer.frame_post_draw


func capture(frames: int, speed: float) -> PackedFloat32Array:
	await capture_frames(frames, speed)
	var image := viewport.get_texture().get_image()
	if OS.has_environment("UPSCALER_TEST_IMAGES"):
		var copy: Image = image.duplicate()
		copy.linear_to_srgb()
		copy.save_png(OS.get_environment("UPSCALER_TEST_IMAGES").path_join("%d_%.2f_%d_%.2f.png" % [viewport.scaling_3d_mode, viewport.scaling_3d_scale, frames, speed]))
	image.convert(Image.FORMAT_RGBF)
	return image.get_data().to_float32_array()


# Root mean square, without the edges, as what is there was just outside of the picture.
func error(pixels: PackedFloat32Array, reference: PackedFloat32Array) -> float:
	const BORDER := 32
	var sum := 0.0
	for y in range(BORDER, SIZE - BORDER):
		for i in range((y * SIZE + BORDER) * 3, ((y + 1) * SIZE - BORDER) * 3):
			var difference := pixels[i] - reference[i]
			sum += difference * difference
	return sqrt(sum / ((SIZE - BORDER * 2) ** 2 * 3))


func check(what: String, value: float, minimum: float, maximum: float) -> void:
	var ok := value >= minimum and value <= maximum
	if not ok:
		failures += 1
	print("%s: %s is %.4f, expected %.4f to %.4f" % ["PASS" if ok else "FAIL", what, value, minimum, maximum])
