extends Node
# Compares lighting with exact results. Needs a GPU, so it's not part of the unit tests:
#     godot --path tests/rendering/probe_gi --rendering-driver vulkan
# The exit code is the number of failed tests. Without hardware ray tracing, the tests that need it are skipped.
# Add the names of some tests after -- to only run these.

const SIZE := 128

var viewport: SubViewport
var environment: Environment
var camera: Camera3D
var scene: Node3D
var failures := 0


func _ready() -> void:
	viewport = SubViewport.new()
	viewport.size = Vector2i(SIZE, SIZE)
	viewport.use_hdr_2d = true
	viewport.own_world_3d = true
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(viewport)
	get_viewport().disable_3d = true

	environment = Environment.new()
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	environment.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED
	environment.probe_gi_short_rays_enabled = true
	var world := WorldEnvironment.new()
	world.environment = environment
	viewport.add_child(world)
	camera = Camera3D.new()
	camera.far = 200.0
	viewport.add_child(camera)

	var hardware := RenderingServer.get_rendering_device().has_feature(RenderingDevice.SUPPORTS_RAY_QUERY)
	await run(test_sun_penumbra)
	await run(test_closed_room)
	await run(test_camera_cut.bind(hardware))
	if hardware:
		await run(test_directional_sky)
		await run(test_reflections)
		await run(test_materials)
		await run(test_reference_restarts)
		await run(test_against_reference)
		await run(test_narrow_streets)
		await run(test_slatted_roof)
	else:
		print("SKIP: The GPU has no hardware ray tracing.")
	print("PROBE GI TEST: ", "PASSED" if failures == 0 else "%d FAILED" % failures)
	get_tree().quit(failures)


func run(test: Callable) -> void:
	var names := OS.get_cmdline_user_args()
	if names.is_empty() or String(test.get_method()).trim_prefix("test_") in names:
		await test.call()


func check(name: String, value: float, minimum: float, maximum: float) -> void:
	var ok := value >= minimum and value <= maximum
	if not ok:
		failures += 1
	print("%s: %s is %.4f, expected %.4f to %.4f" % ["PASS" if ok else "FAIL", name, value, minimum, maximum])


func new_scene() -> void:
	if scene:
		scene.free()
	scene = Node3D.new()
	viewport.add_child(scene)
	environment.probe_gi_enabled = false
	environment.probe_gi_short_rays_enabled = true
	environment.background_mode = Environment.BG_COLOR
	environment.background_color = Color.BLACK


func material(color: Color, texture: Texture2D = null) -> StandardMaterial3D:
	var result := StandardMaterial3D.new()
	result.albedo_color = color.linear_to_srgb()
	result.albedo_texture = texture
	result.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	result.diffuse_mode = BaseMaterial3D.DIFFUSE_LAMBERT
	result.metallic_specular = 0.0
	result.specular_mode = BaseMaterial3D.SPECULAR_DISABLED
	return result


func add_mesh(mesh: Mesh, position: Vector3, mesh_material: Material) -> MeshInstance3D:
	var instance := MeshInstance3D.new()
	instance.mesh = mesh
	instance.position = position
	instance.material_override = mesh_material
	scene.add_child(instance)
	return instance


func add_box(size: Vector3, position: Vector3, mesh_material: Material) -> MeshInstance3D:
	var mesh := BoxMesh.new()
	mesh.size = size
	return add_mesh(mesh, position, mesh_material)


func add_sun(rotation: Vector3) -> DirectionalLight3D:
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = rotation
	sun.light_specular = 0.0
	sun.shadow_enabled = true
	sun.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL
	scene.add_child(sun)
	return sun


# Linear colors.
func capture(frames: int) -> PackedFloat32Array:
	for i in frames:
		await get_tree().process_frame
	await RenderingServer.frame_post_draw
	var image := viewport.get_texture().get_image()
	image.convert(Image.FORMAT_RGBF)
	return image.get_data().to_float32_array()


func average(pixels: PackedFloat32Array) -> float:
	var sum := 0.0
	for value in pixels:
		sum += value
	return sum / pixels.size()


func average_color(pixels: PackedFloat32Array) -> Color:
	var sum := Color.BLACK
	for i in range(0, pixels.size(), 3):
		sum += Color(pixels[i], pixels[i + 1], pixels[i + 2])
	return sum / (pixels.size() / 3)


# The size of the penumbra must match the angular diameter, no matter how far the shadow camera is.
func test_sun_penumbra() -> void:
	new_scene()
	var plane := PlaneMesh.new()
	plane.size = Vector2(100, 100)
	add_mesh(plane, Vector3.ZERO, material(Color(0.5, 0.5, 0.5)))
	add_box(Vector3(50, 0.1, 100), Vector3(-25, 20.05, 0), material(Color.WHITE))
	var sun := add_sun(Vector3(-90, 0, 0))
	sun.directional_shadow_max_distance = 60
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.position = Vector3(0, 10, 0) # Below the blocker.
	camera.rotation_degrees = Vector3(-90, 0, 0)
	for angle: float in [2.0, 5.0]:
		sun.light_angular_distance = angle
		camera.size = 20.0 * tan(deg_to_rad(angle)) * 4.0
		var pixels := await capture(20)
		var row := PackedFloat32Array()
		var highest := 0.0
		for x in SIZE:
			var sum := 0.0
			for y in SIZE:
				sum += pixels[(y * SIZE + x) * 3]
			row.push_back(sum)
			highest = maxf(highest, sum)
		var partial := 0
		for value in row:
			if value > highest * 0.1 and value < highest * 0.9:
				partial += 1
		# The visible part of a disk goes from 10% to 90% over 68.7% of its diameter.
		var exact := 0.687 * 2.0 * 20.0 * tan(deg_to_rad(angle * 0.5))
		check("Penumbra with a sun of %.0f degrees, relative to the exact one" % angle, partial * camera.size / SIZE / exact, 0.85, 1.15)


# Almost nothing gets in through a thin floor that is exactly between two voxels, at the height of some probes.
func test_closed_room() -> void:
	new_scene()
	var grey := material(Color(0.3, 0.3, 0.3))
	var plane := PlaneMesh.new()
	plane.size = Vector2(9, 9)
	add_mesh(plane, Vector3.ZERO, grey)
	add_box(Vector3(9, 0.5, 9), Vector3(0, 4.25, 0), grey)
	for side: float in [-1.0, 1.0]:
		add_box(Vector3(0.5, 4, 9), Vector3(4.25 * side, 2, 0), grey)
		add_box(Vector3(9, 4, 0.5), Vector3(0, 2, 4.25 * side), grey)
	environment.background_color = Color.WHITE
	environment.probe_gi_enabled = true
	environment.probe_gi_probe_spacing = 1.0
	camera.projection = Camera3D.PROJECTION_PERSPECTIVE
	camera.position = Vector3(0, 2, 3.5)
	camera.rotation_degrees = Vector3(-20, 0, 0)
	for tracing: int in [Environment.PROBE_GI_TRACING_COMPUTE, Environment.PROBE_GI_TRACING_HARDWARE]:
		environment.probe_gi_tracing = tracing
		var pixels := await capture(300)
		check("Light on the floor of a closed room with tracing %d" % tracing, average(pixels.slice(pixels.size() / 2)), 0.0, 0.03)


# The light of each direction must come from that direction. Half of the sky is white.
func test_directional_sky() -> void:
	new_scene()
	var sphere := SphereMesh.new()
	sphere.radial_segments = 128
	sphere.rings = 64
	sphere.radius = 1.0
	sphere.height = 2.0
	add_mesh(sphere, Vector3.ZERO, material(Color.WHITE))
	var image := Image.create(256, 128, false, Image.FORMAT_RGBF)
	image.fill_rect(Rect2i(0, 0, 256, 64), Color.WHITE)
	var panorama := PanoramaSkyMaterial.new()
	panorama.panorama = ImageTexture.create_from_image(image)
	environment.sky = Sky.new()
	environment.sky.sky_material = panorama
	environment.background_mode = Environment.BG_SKY
	environment.probe_gi_enabled = true
	environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_HARDWARE
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.position = Vector3(0, 0, 5)
	camera.rotation = Vector3.ZERO
	camera.size = 2.2
	var pixels := await capture(120)
	var error := 0.0
	var total := 0.0
	var count := 0
	for y in SIZE:
		for x in SIZE:
			var position := (Vector2(x, SIZE - 1 - y) + Vector2(0.5, 0.5)) / SIZE * 2.2 - Vector2(1.1, 1.1)
			if position.length_squared() < 0.9:
				var light := pixels[(y * SIZE + x) * 3]
				error += pow(light - (0.5 + 0.5 * position.y), 2.0)
				total += light
				count += 1
	check("Error of a sphere under half a sky", sqrt(error / count), 0.0, 0.03)
	# Averaging frames must not lose light when it's rounded.
	check("Brightness of a sphere under half a sky", total / count, 0.495, 0.505)


# After the camera jumps, the previous frame shows something else at the same place of the screen. Its light must not be used.
func test_camera_cut(hardware: bool) -> void:
	new_scene()
	var grey := material(Color(0.4, 0.4, 0.4))
	add_box(Vector3(60, 0.5, 60), Vector3(0, -0.25, 0), grey)
	for x in range(-3, 4):
		for z in range(-3, 4):
			add_box(Vector3(3, 5, 3), Vector3(x * 4, 2.5, z * 4), grey)
	environment.background_color = Color(0.2, 0.2, 0.2).linear_to_srgb()
	environment.probe_gi_probe_spacing = 8.0
	environment.probe_gi_enabled = true
	camera.projection = Camera3D.PROJECTION_PERSPECTIVE
	camera.rotation_degrees = Vector3(-65, 0, 0)
	# Covers the whole screen before the jump.
	var bright := material(Color.BLACK)
	bright.emission_enabled = true
	bright.emission = Color.WHITE
	bright.emission_energy_multiplier = 20.0
	var quad := QuadMesh.new()
	quad.size = Vector2(1, 1)
	var card := add_mesh(quad, Vector3.ZERO, bright)
	card.gi_mode = GeometryInstance3D.GI_MODE_DISABLED
	var before := Vector3(2, 28, 13)
	card.basis = camera.basis
	card.position = before - camera.basis.z * 0.2
	for tracing: int in [Environment.PROBE_GI_TRACING_COMPUTE, Environment.PROBE_GI_TRACING_HARDWARE]:
		for short_rays: bool in [false, true]:
			if tracing == Environment.PROBE_GI_TRACING_HARDWARE and not hardware or tracing == Environment.PROBE_GI_TRACING_COMPUTE and short_rays:
				continue
			environment.probe_gi_tracing = tracing
			environment.probe_gi_short_rays_enabled = short_rays
			camera.position = before
			await capture(150)
			camera.position = Vector3(2, 24, 12)
			var brightness := PackedFloat32Array()
			for i in 6:
				brightness.push_back(average(await capture(1)))
			var settled := average(await capture(150))
			var worst := 1.0
			for value in brightness:
				if absf(value / settled - 1.0) > absf(worst - 1.0):
					worst = value / settled
			check("Brightness right after a camera cut with tracing %d%s" % [tracing, " and short rays" if short_rays else ""], worst, 0.8, 1.35)


# The camera sees the reflection of the sun in the floor, but the wall behind it doesn't. The previous frame can't tell the difference.
func test_reflections() -> void:
	new_scene()
	viewport.size = Vector2i(SIZE, SIZE) * 4 # The rays need to know how far the floor is.
	environment.background_color = Color(0.1, 0.15, 0.3).linear_to_srgb()
	environment.probe_gi_probe_spacing = 8.0
	environment.probe_gi_enabled = true
	add_box(Vector3(12, 1.5, 0.5), Vector3(0, 0.75, -4), material(Color(0.7, 0.7, 0.7)))
	var sun := add_sun(Vector3(-30, 180, 0))
	sun.light_specular = 1.0
	camera.projection = Camera3D.PROJECTION_PERSPECTIVE
	camera.position = Vector3(0, 2.5, 6)
	camera.look_at(Vector3(0, 0.5, -1))
	var floor_material := material(Color(0.5, 0.5, 0.5))
	add_box(Vector3(30, 0.5, 30), Vector3(0, -0.25, 0), floor_material)
	var area := Rect2()
	area.position = camera.unproject_position(Vector3(-1.5, 1.4, -3.75))
	area.end = camera.unproject_position(Vector3(1.5, 0.1, -3.75))
	for tracing: int in [Environment.PROBE_GI_TRACING_COMPUTE, Environment.PROBE_GI_TRACING_HARDWARE]:
		environment.probe_gi_tracing = tracing
		environment.probe_gi_short_rays_enabled = false
		var wall := PackedFloat32Array()
		for metallic: float in [0.0, 1.0]:
			floor_material.specular_mode = BaseMaterial3D.SPECULAR_DISABLED if metallic == 0.0 else BaseMaterial3D.SPECULAR_SCHLICK_GGX
			floor_material.metallic = metallic
			floor_material.roughness = 1.0 if metallic == 0.0 else 0.4
			await capture(150)
			var image := viewport.get_texture().get_image().get_region(Rect2i(area))
			image.convert(Image.FORMAT_RGBF)
			wall.push_back(average(image.get_data().to_float32_array()))
		# Bounced light treats metals like diffuse surfaces of the same color.
		check("Light from a metal floor on a wall with tracing %d, relative to a matte floor" % tracing, wall[1] / wall[0], 0.7, 1.3)
	viewport.size = Vector2i(SIZE, SIZE)


# Rays must see the same materials as the camera. A wall is lit by a small plate in front of it, which the camera sees from behind.
func test_materials() -> void:
	var halves := Image.create(2, 2, false, Image.FORMAT_RGB8)
	halves.fill_rect(Rect2i(0, 0, 2, 1), Color.RED)
	halves.fill_rect(Rect2i(0, 1, 2, 1), Color.GREEN)
	var texture := ImageTexture.create_from_image(halves)
	var no_uvs := QuadMesh.new().get_mesh_arrays()
	no_uvs[Mesh.ARRAY_TEX_UV] = null
	no_uvs[Mesh.ARRAY_TANGENT] = null
	var with_uvs := QuadMesh.new().get_mesh_arrays()
	var colors := PackedColorArray()
	for vertex: Vector3 in no_uvs[Mesh.ARRAY_VERTEX]:
		colors.push_back(Color.RED if vertex.y > 0.0 else Color.GREEN)
	no_uvs[Mesh.ARRAY_COLOR] = colors
	with_uvs[Mesh.ARRAY_COLOR] = colors

	for test: String in ["texture", "vertex colors", "vertex colors without UVs", "compressed vertex colors without UVs",
			"added emission", "multiplied emission", "added emission texture", "multiplied emission texture",
			"added emission with an albedo texture", "multiplied emission with an albedo texture"]:
		new_scene()
		camera.projection = Camera3D.PROJECTION_ORTHOGONAL
		camera.position = Vector3(0, 0, 5)
		camera.rotation = Vector3.ZERO
		camera.size = 1.0
		environment.probe_gi_probe_spacing = 8.0 # The voxels are as large as the plate.
		var wall := QuadMesh.new()
		wall.size = Vector2(4, 4)
		add_mesh(wall, Vector3.ZERO, material(Color(0.8, 0.8, 0.8)))
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, no_uvs if test.contains("without") else with_uvs, [], {}, Mesh.ARRAY_FLAG_COMPRESS_ATTRIBUTES if test.contains("compressed") else 0)
		var emits := test.contains("emission")
		var plate := material(Color.BLACK if emits else Color.WHITE, texture if test == "texture" or test.contains("albedo") else null)
		plate.vertex_color_use_as_albedo = test.contains("vertex colors")
		plate.emission_enabled = emits
		plate.emission = Color.BLACK if test == "added emission texture" else Color.WHITE
		plate.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY if test.contains("multiplied") else BaseMaterial3D.EMISSION_OP_ADD
		plate.emission_texture = texture if test.contains("emission texture") else null
		var instance := add_mesh(mesh, Vector3(0, 0, 0.15), plate)
		instance.rotation_degrees = Vector3(0, 180, 0) # The camera doesn't see the back.
		if not emits:
			# From the wall to the plate. The wall doesn't get any direct light.
			var light := add_sun(Vector3(0, 180, 0))
			light.shadow_enabled = false
		environment.probe_gi_enabled = true
		environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_REFERENCE
		var pixels := await capture(100)
		var top := Color.BLACK
		var bottom := Color.BLACK
		for y in range(SIZE / 8, SIZE / 4):
			for x in range(SIZE * 3 / 8, SIZE * 5 / 8):
				var a := (y * SIZE + x) * 3
				var b := ((SIZE - 1 - y) * SIZE + x) * 3
				top += Color(pixels[a], pixels[a + 1], pixels[a + 2])
				bottom += Color(pixels[b], pixels[b + 1], pixels[b + 2])
		top /= SIZE * SIZE / 32.0
		bottom /= SIZE * SIZE / 32.0
		if test in ["multiplied emission", "multiplied emission with an albedo texture"]:
			check("Light from %s without its texture" % test, maxf(top.g, bottom.r), 0.0, 0.001)
		elif test in ["added emission", "added emission with an albedo texture"]:
			check("Light from %s" % test, minf(top.g, bottom.r), 0.2, 1.0)
		else:
			check("Light from the red half with %s" % test, minf(top.r, bottom.g), 0.1, 1.0)
			# The halves of the vertex colors blend into each other.
			check("Color of the light with %s" % test, maxf(top.g / top.r, bottom.r / bottom.g), 0.0, 0.5 if test.contains("vertex") else 0.35)


# The reference averages frames as long as nothing changes, so it must notice every change.
func test_reference_restarts() -> void:
	new_scene()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.position = Vector3(0, 0, 5)
	camera.rotation = Vector3.ZERO
	camera.size = 1.0
	var wall := QuadMesh.new()
	wall.size = Vector2(4, 4)
	add_mesh(wall, Vector3.ZERO, material(Color(0.8, 0.8, 0.8)))
	var images: Array[Image] = []
	for color: Color in [Color.RED, Color.GREEN, Color.BLUE]:
		var image := Image.create(4, 4, false, Image.FORMAT_RGB8)
		image.fill(color)
		images.push_back(image)
	var plate := material(Color.WHITE)
	plate.emission_enabled = true
	plate.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY
	plate.emission = Color.WHITE
	plate.emission_texture = ImageTexture.create_from_image(images[0])
	var instance := add_mesh(QuadMesh.new(), Vector3(0, 0, 0.5), plate)
	instance.rotation_degrees = Vector3(0, 180, 0)
	environment.probe_gi_enabled = true
	environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_REFERENCE
	await capture(200)
	plate.emission_texture = ImageTexture.create_from_image(images[1])
	var color := average_color(await capture(20))
	check("Old light in the reference after replacing a texture", color.r / color.g, 0.0, 0.05)
	await capture(200)
	(plate.emission_texture as ImageTexture).update(images[2])
	color = average_color(await capture(20))
	check("Old light in the reference after updating a texture", color.g / color.b, 0.0, 0.05)

	instance.visible = false
	var sky := ProceduralSkyMaterial.new()
	sky.sky_top_color = Color.RED
	sky.sky_horizon_color = Color.RED
	sky.ground_bottom_color = Color.RED
	sky.ground_horizon_color = Color.RED
	environment.sky = Sky.new()
	environment.sky.sky_material = sky
	environment.background_mode = Environment.BG_SKY
	await capture(200)
	sky.sky_top_color = Color.GREEN
	sky.sky_horizon_color = Color.GREEN
	sky.ground_bottom_color = Color.GREEN
	sky.ground_horizon_color = Color.GREEN
	color = average_color(await capture(20))
	check("Old light in the reference after changing the sky", absf(color.r / color.g), 0.0, 0.05)


# Small colored details, contact shadows and several bounces.
func test_against_reference() -> void:
	new_scene()
	# The stripes are much smaller than a voxel.
	var stripes := Image.create(64, 1, false, Image.FORMAT_RGB8)
	for x in 64:
		stripes.set_pixel(x, 0, Color(0.9, 0.05, 0.05) if x < 32 else Color(0.05, 0.05, 0.9))
	var white := material(Color(0.8, 0.8, 0.8))
	var striped := material(Color.WHITE, ImageTexture.create_from_image(stripes))
	add_box(Vector3(12, 0.5, 12), Vector3(0, -0.25, 0), white)
	var quad := QuadMesh.new()
	quad.size = Vector2(2, 4)
	add_mesh(quad, Vector3(0, 2, -2), striped)
	add_box(Vector3(0.5, 1, 0.5), Vector3(-1.2, 0.5, -0.5), white)
	add_box(Vector3(4, 0.2, 2), Vector3(0, 2.6, 1), white)
	add_sun(Vector3(-35, 10, 0))
	environment.background_color = Color(0.1, 0.15, 0.3).linear_to_srgb()
	environment.probe_gi_probe_spacing = 8.0
	camera.projection = Camera3D.PROJECTION_PERSPECTIVE
	camera.position = Vector3(0, 2, 6)
	camera.rotation_degrees = Vector3(-15, 0, 0)
	var direct := await capture(20)
	environment.probe_gi_enabled = true
	environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_REFERENCE
	var reference := await capture(400)
	environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_HARDWARE
	var pixels := await capture(200)

	# Average blocks, so noise doesn't matter.
	var error := 0.0
	var total := 0.0
	var blocks := 0
	for by in range(SIZE / 4, SIZE, 4):
		for bx in range(0, SIZE, 4):
			for c in 3:
				var a := 0.0
				var b := 0.0
				for i in 16:
					var index := ((by + i / 4) * SIZE + bx + i % 4) * 3 + c
					a += pixels[index] - direct[index]
					b += reference[index] - direct[index]
				error += pow((a - b) / 16.0, 2.0)
				total += b / 16.0
				blocks += 1
	check("Error of indirect light, relative to the reference", sqrt(error / blocks) / (total / blocks), 0.0, 0.12)


# Light bounces several times between walls that are closer to each other than the probes, which can't tell how dark it gets.
# Each tile of a grid is compared, because an average over the picture hides dark areas that are too bright.
func test_narrow_streets() -> void:
	new_scene()
	var grey := material(Color(0.4, 0.4, 0.4))
	add_box(Vector3(60, 0.5, 60), Vector3(0, -0.25, 0), grey)
	for x in range(-3, 4):
		for z in range(-3, 4):
			add_box(Vector3(3, 5 + posmod(x * 3 + z * 5, 4), 3), Vector3(x * 4, 2.5, z * 4), grey)
	environment.background_color = Color.WHITE
	environment.probe_gi_probe_spacing = 8.0
	environment.probe_gi_enabled = true
	camera.projection = Camera3D.PROJECTION_PERSPECTIVE
	camera.position = Vector3(2, 24, 12)
	camera.rotation_degrees = Vector3(-65, 0, 0)
	for sunny: bool in [false, true]:
		var streets := "narrow streets"
		if sunny:
			# The roofs are much brighter than the streets behind them.
			streets = "sunny narrow streets"
			environment.background_color = Color(0.1, 0.15, 0.3).linear_to_srgb()
			add_sun(Vector3(-35, 30, 0))
		environment.probe_gi_short_rays_enabled = true
		environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_REFERENCE
		var reference := await capture(400)
		environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_HARDWARE
		check("Error that 95%% of the tiles stay below in %s" % streets, tile_error(await capture(200), reference), 0.0, 0.1)
		# Without rays from the screen, only what is between the probes and visible is known.
		environment.probe_gi_short_rays_enabled = false
		environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_COMPUTE
		var pixels := await capture(200)
		check("Brightness of %s without short rays, compute" % streets, average(pixels) / average(reference), 0.9, 1.1)
		check("Error that 95%% of the tiles stay below in %s without short rays, compute" % streets, tile_error(pixels, reference), 0.0, 0.11 if sunny else 0.2)
		# A few exact rays correct the rest of the picture.
		environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_HARDWARE
		pixels = await capture(200)
		check("Brightness of %s without short rays, hardware" % streets, average(pixels) / average(reference), 0.9, 1.1)
		check("Error that 95%% of the tiles stay below in %s without short rays, hardware" % streets, tile_error(pixels, reference), 0.0, 0.07 if sunny else 0.125)
	environment.probe_gi_short_rays_enabled = true


# The sun shines between slats that are much thinner than the voxels, on a floor that lights the wall. The camera doesn't see that floor.
func test_slatted_roof() -> void:
	new_scene()
	# Without this, the voxels of the previous test are kept, as Probe GI is not off for a whole frame.
	await capture(2)
	var grey := material(Color(0.6, 0.6, 0.6))
	add_box(Vector3(60, 0.5, 60), Vector3(0, -0.25, 0), grey)
	add_box(Vector3(24, 6, 1), Vector3(0, 3, -6), grey)
	for x in range(-10, 11):
		add_box(Vector3(0.15, 0.15, 12), Vector3(x * 1.2, 6, 0), grey)
	add_box(Vector3(24, 3, 0.5), Vector3(0, 1.5, 6), grey)
	environment.background_color = Color(0.05, 0.05, 0.05).linear_to_srgb()
	environment.probe_gi_probe_spacing = 8.0
	environment.probe_gi_enabled = true
	camera.projection = Camera3D.PROJECTION_PERSPECTIVE
	camera.position = Vector3(0, 2.5, 14)
	camera.rotation_degrees = Vector3(5, 0, 0)
	# From behind the wall, so it's only lit by the floor.
	add_sun(Vector3(-60, 180, 0))
	environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_REFERENCE
	var reference := await capture(400)
	environment.probe_gi_short_rays_enabled = false
	environment.probe_gi_tracing = Environment.PROBE_GI_TRACING_COMPUTE
	var pixels := await capture(200)
	check("Brightness below a slatted roof without short rays, compute", average(pixels) / average(reference), 0.9, 1.1)
	check("Error that 95% of the tiles stay below, below a slatted roof without short rays, compute", tile_error(pixels, reference), 0.0, 0.28)
	environment.probe_gi_short_rays_enabled = true


# The relative error that 95% of the tiles stay below. Also prints how the errors are distributed, as it says nothing about the other 5%.
func tile_error(pixels: PackedFloat32Array, reference: PackedFloat32Array) -> float:
	var errors := PackedFloat32Array()
	for by in range(0, SIZE, 8):
		for bx in range(0, SIZE, 8):
			var a := 0.0
			var b := 0.0
			for i in 64:
				var index := ((by + i / 8) * SIZE + bx + i % 8) * 3
				a += pixels[index]
				b += reference[index]
			errors.push_back(absf(a / b - 1.0))
	errors.sort()
	var count := errors.size()
	print("INFO: Tile errors: median %.4f, 95%% below %.4f, 99%% below %.4f, average of the worst 5%% %.4f" % [errors[count / 2], errors[count * 95 / 100], errors[count * 99 / 100], average(errors.slice(count * 95 / 100))])
	return errors[count * 95 / 100]
