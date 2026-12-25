extends Node3D

const SUN := Vector3(-0.74, 0.79, -0.28)
const CAMERA := Vector3(0, 3.6, 9)
var rng := RandomNumberGenerator.new()
var noise := FastNoiseLite.new()
var materials: Array[ShaderMaterial] = []
var ground: ShaderMaterial
var blades: ShaderMaterial
var leaves: ShaderMaterial
var canopy_vertices := 0
var sky_material: ShaderMaterial
var volume := ImageTexture3D.new()
var env := Environment.new()
var camera := Camera3D.new()
var clock := 0.0
var paused := false
var cloudy := true
var args := OS.get_cmdline_user_args()


func make_material(shader: Shader) -> ShaderMaterial:
	var mat := ShaderMaterial.new()
	mat.shader = shader
	mat.set_shader_parameter("field", volume)
	mat.set_shader_parameter("to_sun", SUN.normalized())
	materials.append(mat)
	return mat


# Resolve at runtime so older builds can still open the sample at native resolution.
const UPSCALERS := ["native", "fsr4", "dlss45", "xess"]
var upscaler := "native"


func select_upscaler(mode: String) -> void:
	var viewport := get_viewport()
	var key := "SCALING_3D_MODE_" + mode.to_upper()
	if mode != "native" and not ClassDB.class_has_integer_constant("Viewport", key):
		push_error("This engine build does not include " + mode)
		return
	upscaler = mode
	if mode == "native":
		viewport.scaling_3d_mode = Viewport.SCALING_3D_MODE_BILINEAR
		viewport.scaling_3d_scale = 1.0
		viewport.msaa_3d = Viewport.MSAA_2X
	else:
		viewport.msaa_3d = Viewport.MSAA_DISABLED
		viewport.scaling_3d_scale = 2.0 / 3.0
		viewport.scaling_3d_mode = ClassDB.class_get_integer_constant("Viewport", key) as Viewport.Scaling3DMode
	print("Wind Hills requested ", mode, " at scale ", viewport.scaling_3d_scale)


func _ready() -> void:
	for mode in UPSCALERS:
		if args.has(mode):
			select_upscaler(mode)
			break
	if args.has("capture"):
		# Only benchmark captures use a fixed render target.
		var window := get_window()
		window.content_scale_size = Vector2i(3840, 2160) if args.has("4k") else Vector2i(1920, 1080)
		window.content_scale_aspect = Window.CONTENT_SCALE_ASPECT_KEEP
		window.content_scale_mode = Window.CONTENT_SCALE_MODE_VIEWPORT
	rng.seed = 419
	noise.seed = 765
	noise.frequency = 0.064
	noise.fractal_octaves = 4
	var cloud := FastNoiseLite.new()
	cloud.seed = 381
	cloud.frequency = 0.058
	cloud.fractal_octaves = 4
	var slices := cloud.get_seamless_image_3d(96, 96, 96, false, 0.25)
	volume.create(slices[0].get_format(), 96, 96, 96, false, slices)
	ground = make_material(preload("res://meadow.gdshader"))
	blades = make_material(ground.shader)
	blades.set_shader_parameter("grass", true)
	leaves = make_material(ground.shader)
	leaves.set_shader_parameter("leaves", true)
	sky_material = make_material(preload("res://sky.gdshader"))
	env.background_mode = Environment.BG_SKY
	env.sky = Sky.new()
	env.sky.sky_material = sky_material
	env.sky.process_mode = Sky.PROCESS_MODE_REALTIME
	# ProbeGI supplies the diffuse fill in shadow. Turning it off isolates the sun.
	env.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	env.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED
	env.probe_gi_enabled = not args.has("no-gi")
	var rt := RenderingServer.get_rendering_device().has_feature(RenderingDevice.SUPPORTS_RAY_QUERY)
	env.probe_gi_tracing = Environment.PROBE_GI_TRACING_HARDWARE if rt and not args.has("compute") else Environment.PROBE_GI_TRACING_COMPUTE
	env.probe_gi_short_rays_enabled = env.probe_gi_tracing == Environment.PROBE_GI_TRACING_HARDWARE
	env.probe_gi_probe_spacing = 1.5
	env.probe_gi_cascades = 4
	env.probe_gi_energy = 0.67
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.tonemap_white = 4.0
	env.fog_enabled = true
	env.fog_light_color = Color("beddeb")
	env.fog_density = 0.0032
	env.fog_sky_affect = 0.0
	env.fog_sun_scatter = 0.15
	camera.environment = env
	camera.fov = 57
	camera.position = CAMERA
	add_child(camera)
	camera.look_at(Vector3(0, 5.2, -18))
	var sun := DirectionalLight3D.new()
	sun.light_energy = 1.65
	sun.light_color = Color("fff0d4")
	sun.light_angular_distance = 0.85
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 100
	add_child(sun)
	sun.look_at(-SUN)
	print("Wind Hills | ProbeGI enabled ", env.probe_gi_enabled, " tracing ", env.probe_gi_tracing, " short rays ", env.probe_gi_short_rays_enabled)
	terrain()
	grove()
	meadow()
	flowers()
	paused = args.has("capture")
	if args.has("later"):
		clock = 7.5
	cloudy = not args.has("clear")
	update_weather()
	if paused:
		for i in 96:
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		var image := get_viewport().get_texture().get_image()
		var file := "res://hills.png"
		if args.has("4k"):
			file = "res://hills_4k.png"
		elif args.has("compute"):
			file = "res://compute.png"
		elif args.has("later"):
			file = "res://later.png"
		elif args.has("no-gi"):
			file = "res://direct.png"
		elif args.has("clear"):
			file = "res://clear.png"
		if upscaler != "native":
			file = file.get_basename() + "_" + upscaler + ".png"
		var error := image.save_png(file)
		print("Saved ", image.get_size(), " ", file, " ", error_string(error))
		get_tree().quit(error)


func height(x: float, z: float) -> float:
	var main := 2.35 * sin(0.135*x - 0.086*z - 1.1) + 1.65 * cos(0.206*z + 0.07*x)
	var distant := smoothstep(25.0, 100.0, -z) * (8.0 + 5.0 * sin(x*0.1+z*0.07) + 6.0 * noise.get_noise_2d(x*0.38,z*0.38))
	return main + distant + 0.55 * noise.get_noise_2d(x*0.56,z*0.56)


func slope(x: float, z: float) -> Vector3:
	return Vector3(height(x-0.1,z)-height(x+0.1,z), 0.2, height(x,z-0.1)-height(x,z+0.1)).normalized()


func trail(x: float, z: float) -> float:
	var center := 3.6*sin(z*0.23+1.4) + 1.8 + 0.18 * noise.get_noise_2d(x*4,z*4)
	return absf(x-center) + maxf(-z-26,0.0)*0.4


func meadow_color(x: float, z: float) -> Color:
	var patches := noise.get_noise_2d(x,z)*0.72 + noise.get_noise_2d(x*3,z*3)*0.16
	return Color(0.055,0.26,0.089).lerp(Color(0.54,0.72,0.09),clampf(0.45+patches,0.0,1.0))


func put(st: SurfaceTool, p: Vector3, n: Vector3, c: Color, tip := 0.0) -> void:
	st.set_normal(n)
	st.set_color(c)
	st.set_uv(Vector2(0,tip))
	st.add_vertex(p)


func finish(st: SurfaceTool, mat: Material, label: String, contribute := true) -> void:
	var mi := MeshInstance3D.new()
	mi.name = label
	mi.mesh = st.commit()
	mi.material_override = mat
	mi.gi_mode = GeometryInstance3D.GI_MODE_STATIC if contribute else GeometryInstance3D.GI_MODE_DISABLED
	add_child(mi)


func terrain() -> void:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	const WIDTH := 321
	for j in 229:
		var z := 13.0 - j * 0.36 - pow(maxf(j-130,0),2)*0.0065
		for i in WIDTH:
			var u := i-160
			var x := u*0.31 + signi(u)*pow(maxi(absi(u)-90,0),2)*0.016
			var c := meadow_color(x,z)
			var path := 1.0-smoothstep(0.63,1.15,trail(x,z))
			c = c.lerp(Color(0.52,0.33,0.14)*(1.0+noise.get_noise_2d(x*6,z*6)*0.15),path)
			c = c.lerp(Color(0.058,0.22,0.16),smoothstep(27,95,-z))
			put(st,Vector3(x,height(x,z),z),slope(x,z),c)
			if i and j:
				var k := j*WIDTH+i
				for idx in [k-WIDTH-1,k-1,k,k-WIDTH-1,k,k-WIDTH]:
					st.add_index(idx)
	finish(st,ground,"Rolling meadows")
	st = SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for j in 66:
		var z := -94.0-2.0*j
		for i in 361:
			var x := (i-180)*1.6
			var ridge := 0.5+0.5*sin(0.063*x+0.014*z)
			var peaks := 22.0+18.0*ridge+noise.get_noise_2d(x*0.43,z*0.43)*21.0
			var p := Vector3(x,peaks*smoothstep(0,30,j)-4.5,z)
			var c := Color(0.067,0.155,0.24).lerp(Color(0.8,0.91,1.0),smoothstep(32,38,p.y))
			put(st,p,Vector3.UP,c)
			if i and j:
				var k := j*361+i
				for idx in [k-362,k-1,k,k-362,k,k-361]:
					st.add_index(idx)
	st.generate_normals()
	finish(st,ground,"Far peaks",false)


func clump() -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 9:
		var a := i*2.4
		var side := Vector3(cos(a),0,sin(a))
		var root := side * rng.randf_range(0.025,0.25) - Vector3.UP*0.045
		var high := rng.randf_range(0.33,0.66)
		var lean := side * rng.randf_range(0.056,0.21)
		var right := side.rotated(Vector3.UP,0.83)*rng.randf_range(0.015,0.039)
		var mid := root + lean*0.28 + Vector3.UP*high*0.58
		var tip := root + lean + Vector3.UP*high
		var tint := Color.WHITE*rng.randf_range(0.69,1.0)
		var points := [root-right,root+right,mid-right*0.67,mid+right*0.67,tip]
		for idx in [0,2,1,1,2,3,2,4,3]:
			put(st,points[idx],Vector3.UP,tint,[0.0,0.0,0.58,0.58,1.0][idx])
	return st.commit()


func meadow() -> void:
	# Reuse one curved tuft across patches. Blade normals follow the slope so gusts
	# read as broad bands of changing light instead of noisy individual facets.
	var tuft := clump()
	for row in 6:
		for col in range(-row-1,row+2):
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.use_custom_data = true
			mm.mesh = tuft
			mm.instance_count = [1650,1320,900,570,345,190][row]
			var count := 0
			for i in mm.instance_count:
				var x := (col + rng.randf() - 0.5)*7.0
				var z := 9.0 - (row+rng.randf())*7.0
				var edge := smoothstep(0.72,1.26,trail(x,z))
				if edge < 0.025 or absf(x) > 2.0 + (10.0-z)*1.08:
					continue
				var n := slope(x,z)
				var scale_factor := rng.randf_range(0.65,1.14)*edge
				var b := Basis(Quaternion(Vector3.UP,n))*Basis(Vector3.UP,rng.randf()*TAU)
				var width := scale_factor*(1.0+row*0.15)
				b = b.scaled_local(Vector3(width,scale_factor,width))
				mm.set_instance_transform(count,Transform3D(b,Vector3(x,height(x,z),z)))
				mm.set_instance_custom_data(count,meadow_color(x,z))
				count += 1
			mm.visible_instance_count = count
			var patch := MultiMeshInstance3D.new()
			patch.multimesh = mm
			patch.material_override = blades
			patch.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			patch.gi_mode = GeometryInstance3D.GI_MODE_DISABLED
			patch.extra_cull_margin = 0.6
			add_child(patch)


func branch(st: SurfaceTool, start: Vector3, end: Vector3, r: float, top: float) -> void:
	var axis := (end-start).normalized()
	var radial := axis.cross(Vector3.FORWARD).normalized()
	for i in 8:
		var n := radial.rotated(axis,i*TAU/8)
		var m := radial.rotated(axis,(i+1)*TAU/8)
		var color := Color(0.15,0.067,0.03) * rng.randf_range(0.72,1.15)
		for p in [start+n*r,end+n*top,start+m*r,start+m*r,end+n*top,end+m*top]:
			put(st,p,(n+m).normalized(),color)



# Each crown adds a closed, uneven ellipsoid and a fringe of leaf clusters.
func crown(st: SurfaceTool, center: Vector3, radius: Vector3, color: Color) -> void:
	var start := canopy_vertices
	canopy_vertices += 108
	for j in 9:
		var a := PI*j/8
		for i in 12:
			var n := Vector3(sin(a)*cos(i*TAU/12),cos(a),sin(a)*sin(i*TAU/12))
			var p := center + radius*n*(rng.randf_range(0.89,1.12) if j>0 and j<8 else 1.0)
			var c := color.lerp(Color(0.028,0.115,0.048),0.7*(1.0-smoothstep(-0.65,0.5,n.y)))
			put(st,p,n,c)
			if j:
				var k := start+j*12+i
				var l := start+j*12+(i+1)%12
				for idx in [k-12,k,l,l,l-12,k-12]:
					st.add_index(idx)
	for i in 330:
		var n := Vector3(rng.randfn(),rng.randfn(),rng.randfn()).normalized()
		var p := center + radius*n*rng.randf_range(0.92,1.045)
		var side := n.cross(Vector3.FORWARD).normalized()*radius.x*0.06
		var axis := side.cross(n).rotated(n,rng.randf_range(-0.78,0.78))
		var tint := color*rng.randf_range(0.84,1.28)*(0.87+n.y*0.18)
		var base := canopy_vertices
		canopy_vertices += 4
		for q in [p-side,p+side,p+axis*1.6+n*side.length(),p-axis*1.7-n*0.15]:
			put(st,q,n,tint)
		for idx in [0,2,1,1,3,0]:
			st.add_index(base+idx)


func grove() -> void:
	var wood := SurfaceTool.new()
	var foliage := SurfaceTool.new()
	wood.begin(Mesh.PRIMITIVE_TRIANGLES)
	foliage.begin(Mesh.PRIMITIVE_TRIANGLES)
	for tree in [Vector3(-6,1.25,-5),Vector3(-9,0.72,-9),Vector3(8,1.05,-11),Vector3(12,0.67,-12),Vector3(1,0.63,-23),Vector3(-3,0.53,-25),Vector3(17,0.91,-26),Vector3(-20,1,-27)]:
		var s: float = tree.y
		var foot := Vector3(tree.x,height(tree.x,tree.z)-0.25,tree.z)
		var fork := foot+Vector3(0.22,2.4,-0.12)*s
		branch(wood,foot,fork,0.38*s,0.23*s)
		for i in 7:
			var dir := Vector3(cos(i*2.4),0,sin(i*2.4))
			var elbow := fork+(dir*0.82+Vector3.UP*(0.43+i*0.18))*s
			var end := elbow+(dir*(1.22-i*0.19)+Vector3.UP*(0.96+i*0.23))*s
			branch(wood,fork,elbow,0.155*s,0.105*s)
			branch(wood,elbow,end,0.106*s,0.037*s)
			var tint := Color(0.08,0.29,0.055).lerp(Color(0.44,0.63,0.055),rng.randf_range(0.07,0.45)+0.05*i)
			crown(foliage,end,Vector3(1.68,1.32,1.65)*s,tint)
			crown(foliage,end+dir*s*0.95-Vector3.UP*s*0.27,Vector3(1.04,0.77,1.17)*s,tint)
	finish(wood,ground,"Trunks")
	finish(foliage,leaves,"Canopies")


func flowers() -> void:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for patch in 115:
		var px := rng.randf_range(-15,15)
		var pz := rng.randf_range(-19,7)
		var tint: Color = [Color(1.0,0.93,0.72),Color(1.0,0.55,0.045),Color(0.52,0.46,1.0)][patch%3]
		for flower in 19:
			var x := px + rng.randfn()*0.76
			var z := pz + rng.randfn()*0.57
			if trail(x,z) < 0.87 or absf(x) > 1.0+(9.0-z):
				continue
			var root := Vector3(x,height(x,z),z)
			var p := root + Vector3(rng.randf_range(-0.09,0.09),rng.randf_range(0.36,0.66),0)
			var axis := Vector3(rng.randf_range(-0.56,0.56),1,rng.randf_range(0.0,1.45)).normalized()
			for q in [root-Vector3.RIGHT*0.013,root+Vector3.RIGHT*0.013,p]:
				put(st,q,Vector3.UP,Color(0.085,0.23,0.027))
			var size := rng.randf_range(0.039,0.08)
			for i in 5:
				var side := axis.cross(Vector3.RIGHT).rotated(axis,i*TAU/5.0)*size
				var wing := side.cross(axis)*0.46
				var end := p+side+axis*size*0.4
				put(st,p,axis,Color(1,0.42,0.02))
				put(st,end-wing,axis,tint)
				put(st,end+wing,axis,tint)
	finish(st,leaves,"Wildflowers",false)


func update_weather() -> void:
	for mat in materials:
		mat.set_shader_parameter("seconds",clock)
		mat.set_shader_parameter("cover",1.0 if cloudy else 0.0)


func _process(delta: float) -> void:
	if not args.has("capture"):
		var direction := Vector3(
			int(Input.is_physical_key_pressed(KEY_D)) - int(Input.is_physical_key_pressed(KEY_A)),
			int(Input.is_physical_key_pressed(KEY_E)) - int(Input.is_physical_key_pressed(KEY_Q)),
			int(Input.is_physical_key_pressed(KEY_S)) - int(Input.is_physical_key_pressed(KEY_W))
		)
		var p := camera.position + camera.basis * direction.normalized() * delta * 5.0
		p.z = clampf(p.z, -25.0, 9.0)
		p.x = clampf(p.x, -18.0, 18.0)
		p.y = clampf(p.y, height(p.x, p.z) + 0.75, 15.0)
		camera.position = p
	if not paused:
		clock += delta
		update_weather()


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseMotion and Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT):
		camera.rotation.y -= event.relative.x * 0.003
		camera.rotation.x = clampf(camera.rotation.x - event.relative.y * 0.003, -1.35, 1.35)


func _unhandled_key_input(event: InputEvent) -> void:
	if event.is_pressed() and not event.is_echo():
		match event.physical_keycode:
			KEY_F1, KEY_F2, KEY_F3, KEY_F4:
				select_upscaler(UPSCALERS[event.physical_keycode - KEY_F1])
			KEY_R:
				camera.position = CAMERA
				camera.look_at(Vector3(0, 5.2, -18))
			KEY_SPACE: paused = not paused
			KEY_G: env.probe_gi_enabled = not env.probe_gi_enabled
			KEY_C:
				cloudy = not cloudy
				update_weather()
			KEY_ESCAPE: get_tree().quit()
