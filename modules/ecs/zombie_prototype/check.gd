extends SceneTree
# Test run without a keyboard: compares the versions, measures them, and saves pictures.
#   godot --path . --script check.gd -- [report] [exact] [language] [semantics] [outside] [looks] [used] [crowd] [compare] [measure] [shots] [bot]
const NAMES := ["scripts  ", "batch VM ", "C by hand"]
const NORMAL := 0
const BATCH := 1
const PACKED := 2
var game: Node3D

func _initialize() -> void:
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	seed(7)
	game = load("res://main.tscn").instantiate()
	root.add_child(game)
	run.call_deferred()

func wait(n: int) -> void:
	for i in n:
		await process_frame

func run() -> void:
	var a := OS.get_cmdline_user_args()
	await wait(5)
	if "report" in a: report()
	if "exact" in a: exact()
	if "language" in a: language()
	if "semantics" in a: await semantics()
	if "outside" in a: await outside()
	if "used" in a: used()
	if "looks" in a: await looks()
	if "compare" in a: compare()
	if "crowd" in a: await crowd()
	if "shots" in a: await shots()
	if "measure" in a: await measure()
	if "bot" in a: await bot()
	quit()

func use(version: int, state: PackedFloat32Array) -> void:
	game.version = version
	game._show_zombies(state)

func report() -> void:
	for merge in [true, false]:
		game.batch.merge_smallest = merge
		use(BATCH, game._new_state(5000))
		print("merge %s\n%s" % [merge, game.batch.get_report()])
	game.batch.merge_smallest = true

# Runs zombie.cgd with the normal VM and with the batch VM, from the same start and
# with the shooting, the kills and the bites. Every value must be the same bit for bit.
func exact() -> void:
	for merge in [true, false]:
		game.batch.merge_smallest = merge
		for n in [1, 255, 256, 257, 3000]:
			var first := play(NORMAL, n)
			var second := play(BATCH, n)
			var at := first_difference(first, second)
			print("%d zombies, merge %s: %s (%d kills, %d steps redone)" % [n, merge, "IDENTICAL after 900 steps" if at < 0 else "DIFFERENT from step %d: %s / %s" % [at + 1, first[at].slice(0, 5), second[at].slice(0, 5)], second[-1][1], redone])
	game.batch.merge_smallest = true
	# This comparison must fail: one zombie starts 0.0001 m further.
	print("control: %s" % ("a small change is found from step %d" % (first_difference(play(NORMAL, 300), play(BATCH, 300, 0.0001)) + 1)))

func first_difference(a: Array, b: Array) -> int:
	for i in a.size():
		if a[i] != b[i]: return i
	return -1

var redone := 0

# One entry for each step: the player's health, kills, the closest zombie and all positions.
func play(version: int, n: int, shift := 0.0) -> Array:
	seed(11)
	game.set_process(false); game.player.set_process(false); game.horde.set_process(false)
	game.horde.kills = 0
	game.player.health = 100.0; game.player.position = Vector3(3, 0, 5)
	var state := PackedFloat32Array()
	for i in n: state.append_array([randf_range(-40, 40), randf_range(-40, 40), randf_range(2.5, 5.5), randf_range(5, 100)])
	state[4 * (n / 2)] += shift
	use(version, state)
	game.batch.set_process(false)
	var result := []
	for z in game.horde.get_children(): z.set_process(false)
	for step in 900:
		var delta := 0.011 + 0.002 * (step % 5)
		if step % 40 == 0: game.player.health = 100.0
		game.player.test_move = Vector2(cos(step * 0.02), sin(step * 0.03))
		game.player._process(delta)
		game.horde._process(delta)
		if version == BATCH:
			game.batch.step(delta)
		else:
			for z in game.horde.get_children(): z._process(delta)
		var entry := [game.player.health, game.horde.kills, game.horde._new_distance, game.horde._new_closest.get_index(), hash(game.horde._new_count), hash(game.horde._new_sum)]
		if step % 30 == 29:
			entry.append(hash(game.horde.save_state()))
			var turns := PackedVector3Array()
			for z in game.horde.get_children(): turns.append(z.rotation)
			entry.append(hash(turns))
		result.append(entry)
	if version == BATCH: redone = game.batch.get_timings().redone_steps
	return result

# The C version was written by hand and rounds differently, so it only comes close.
func compare() -> void:
	game.set_process(false); game.player.set_process(false); game.horde.set_process(false)
	game.player.position = Vector3(3, 0, 5)
	var state: PackedFloat32Array = game._new_state(5000)
	use(BATCH, state); game.batch.set_process(false)
	game.packed_zombies.load_native(state)
	for s in 600:
		game.player.health = 0.0 # Nobody shoots.
		game.horde._process(0.016)
		game.batch.step(0.016)
		game.packed_zombies.step_native(0.016, 3, 5, 0, Horde.PUSH, Horde.SPAWN_DISTANCE)
		if s in [0, 59, 299, 599]:
			var x: PackedFloat32Array = game.horde.save_state(); var y: PackedFloat32Array = game.packed_zombies.save_native()
			var d := []
			for i in range(0, x.size(), 4): d.append(Vector2(x[i] - y[i], x[i + 1] - y[i + 1]).length())
			d.sort()
			print("step %d: position difference median %.5f m, 99%% below %.5f m, worst %.5f m" % [s + 1, d[2500], d[4950], d[4999]])
	resume()

func resume() -> void:
	game.horde.set_process(true); game.player.set_process(true); game.set_process(true); game.restart()

func median(values: Array) -> float:
	values.sort()
	return values[values.size() / 2]

func measure() -> void:
	resume()
	for n in [1000, 5000, 10000, 20000, 50000]:
		for version in 3:
			if n > 20000 and version == NORMAL: continue
			seed(7); game.count = n; game.version = version; game.restart(); game.player.speed = 9.0
			var frames := []; var loops := []; var parts := {}
			var end := Time.get_ticks_msec() + 4000; var from := Time.get_ticks_msec() + 1500
			while Time.get_ticks_msec() < end:
				game.player.health = 100.0
				var angle := Time.get_ticks_msec() * 0.0007
				game.player.test_move = Vector2(cos(angle), sin(angle))
				var t := Time.get_ticks_usec(); await process_frame
				if Time.get_ticks_msec() <= from: continue
				frames.append((Time.get_ticks_usec() - t) / 1000.0)
				loops.append(game.packed_zombies.step_ms)
				if version == BATCH:
					var timings: Dictionary = game.batch.get_timings()
					for part in timings:
						if not parts.has(part): parts[part] = []
						parts[part].append(timings[part])
			var middle := median(frames)
			var line := "%5d zombies, %s: frame %6.2f ms (%d fps), slowest 1%% %.2f ms" % [n, NAMES[version], middle, int(1000.0 / middle), frames[int(frames.size() * 0.99)]]
			if version == PACKED: line += ", loop %.3f ms" % median(loops)
			for part in parts: line += ", %s %s" % [part, median(parts[part])]
			print(line)

func shots() -> void:
	for version in 3:
		seed(7); game.count = 5000; game.version = version; game.restart()
		game.player.position = Vector3(0, 0, 0); game.player.speed = 9.0
		var end := Time.get_ticks_msec() + 5000
		while Time.get_ticks_msec() < end:
			game.player.health = 80.0
			var angle := Time.get_ticks_msec() * 0.0012
			game.player.test_move = Vector2(cos(angle), sin(angle)); await process_frame
		await RenderingServer.frame_post_draw
		var path: String = OS.get_environment("SHOTS") + ["/scripts.png", "/batch.png", "/packed.png"][version]
		print("saved ", path, " ", root.get_texture().get_image().save_png(path))

# Two simple players: one runs straight to the exit, one steers around zombies.
func bot() -> void:
	game.version = PACKED; Engine.time_scale = 4.0
	for careful in [false, true]:
		var won := 0; var left := []
		for turn in 4:
			seed(100 + turn); game.count = 5000; game.restart(); game.player.speed = 9.0
			while not game.finished:
				var to: Vector3 = game.exit.position - game.player.position
				var go := Vector2(to.x, to.z).normalized()
				if careful:
					var s: PackedFloat32Array = game.packed_zombies.save_native(); var away := Vector2.ZERO
					var me := Vector2(game.player.position.x, game.player.position.z)
					for i in range(0, s.size(), 4):
						var d := me - Vector2(s[i], s[i + 1]); var l := d.length()
						if l < 6.0 and l > 0.01: away += d / (l * l * l)
					go = (go + away * 4.0).normalized()
				game.player.test_move = go; await process_frame
			if game.player.is_alive(): won += 1; left.append(int(game.player.health))
		print("bot, %s: escaped %d of 4, health left %s" % ["careful" if careful else "straight", won, left])

# The same comparison for a script with uneven branches, and a script that must be refused.
func language() -> void:
	for n in [1, 5000]:
		var first := play_test(false, n, true)
		for merge in [true, false]:
			var at := first_difference(first, play_test(true, n, merge))
			print("test script, %d objects, merge %s: %s" % [n, merge, "IDENTICAL after 500 steps" if at < 0 else "DIFFERENT from step %d" % (at + 1)])
	var batch := ECSScriptBatch.new(); root.add_child(batch)
	var node := Node3D.new(); node.set_script(load("res://vm_tests/unsupported.cgd")); root.add_child(node)
	print("unsupported script: accepted %s, still running normally %s, reason: %s" % [batch.take_over([node]), node.is_processing(), batch.get_failure()])
	node.free(); batch.free()

func play_test(batched: bool, n: int, merge: bool) -> Array:
	seed(5)
	var holder := Node3D.new(); root.add_child(holder)
	var shared: Node3D = load("res://vm_tests/shared.cgd").new(); root.add_child(shared); shared.position = Vector3(1, 2, 3)
	var health: Node3D = load("res://vm_tests/health.cgd").new(); root.add_child(health)
	for i in n:
		var object: Node3D = load("res://vm_tests/object.cgd").new()
		object.kind = i % 3; object.energy = randf(); object.shared = shared; object.health = health; object.awake = i % 7 != 0
		object.position = Vector3(randf(), randf(), randf()); holder.add_child(object); object.set_process(false)
	var batch := ECSScriptBatch.new(); root.add_child(batch); batch.merge_smallest = merge
	if batched:
		if not batch.take_over(holder.get_children()): print("refused: ", batch.get_failure())
		batch.set_process(false)
		if n > 1: print(batch.get_report().strip_edges())
	var result := []
	var objects := holder.get_children(); var times := []
	for step in 500:
		var start := Time.get_ticks_usec()
		if batched: batch.step(0.016)
		else:
			for object in objects: object._process(0.016)
		times.append((Time.get_ticks_usec() - start) / 1000.0)
		var entry := [shared.total, shared.largest, shared.largest_owner.get_index() if shared.largest_owner else -1, shared.sum_of_positions, shared.running, health.health, hash(shared.counts), hash(shared.values), hash(shared.points)]
		var own := []
		for object in holder.get_children(): own.append([object.steps, object.awake, object.energy, object.drift, object.position, object.rotation])
		entry.append(hash(own)); result.append(entry)
	if n > 1: print("test script, %d objects, %s: %.3f ms per step, %s" % [n, "batch VM" if batched else "normal VM", median(times), batch.get_timings()])
	batch.free(); holder.free(); shared.free(); health.free()
	return result

# A player who stands still until the crowd arrives.
func crowd() -> void:
	resume()
	for version in [NORMAL, BATCH]:
		seed(7); game.count = 5000; game.version = version; game.restart()
		game.player.position = Vector3.ZERO; game.player.speed = 0.0
		Engine.time_scale = 8.0; await create_timer(40.0).timeout; Engine.time_scale = 1.0
		var frames := []
		for i in 400:
			game.player.health = 100.0
			var t := Time.get_ticks_usec(); await process_frame
			frames.append((Time.get_ticks_usec() - t) / 1000.0)
		print("crowd of 5000, %s: frame %.2f ms, script %.3f ms" % [NAMES[version], median(frames), game.batch.get_timings().script if version == BATCH else 0.0])
	game.player.speed = 9.0

# Short scripts where doing things in another order gives another result. The batch
# may refuse a script, but it may never accept one and give a different result.
var failed := 0

func semantics() -> void:
	case("one bullet for everyone", "ammo", "ammo", ["ammo"], ["ammo"])
	case("a signal changes the caller", "cb", "cb", ["health"], ["cheers", "killed"], func(o, s, _i): s.died.connect(o.on_died))
	case("one call reads what another wrote", "score", "score", ["points"], [], func(o, s, i):
		if i == 0: other = load("res://vm_tests/cases/shared_display.cgd").new(); other.score = s; root.add_child(other)
		o.display = other)
	case("the previous best value", "best", "best", ["best", "previous_best"], [], func(o, _s, i): o.distance = 10.0 - i)
	case("return of a call without a result", "ret", "none", [], ["velocity"])
	case("a condition that changes", "tern", "none", [], ["result", "enabled"])
	case("a condition that changes, with &&", "and", "none", [], ["calls", "enabled"])
	case("an argument that changes", "order", "none", [], ["result", "value"])
	case("two variables, one array", "alias", "alias", ["observed", "first"], [])
	print("(the next errors are part of the test)")
	case("an index outside of an array", "items", "items", ["consumed"], ["health"], func(o, _s, i): o.index = i * 2)
	case("division by zero in another branch", "div", "none", [], ["value"], func(o, _s, i): o.distance = i)
	case("a rare branch the batch cannot run", "rare", "none", [], ["steps", "value", "child_count"], Callable(), 6)
	case("a signal in the middle of a step", "player", "player", ["health", "hits", "log"], ["steps", "position"], Callable(), 6)
	case("a signal removes an object", "player", "player", ["health", "hits", "log"], ["steps", "position"], func(o, s, i):
		if i == 2: s.hit.connect(o.free), 6)
	case("an object is removed between steps", "player", "player", ["health", "hits"], ["steps", "position"], func(_o, s, _i): s.limit = -1, 6, func(h, step): if step == 2: h.get_child(1).free())
	case("a value changed from outside", "player", "player", ["health", "hits"], ["steps"], func(_o, s, _i): s.limit = -1, 6, func(h, step): if step == 3: h.get_child(0).shared.shielded = true)
	case("each follows the one before", "chain", "none", [], ["position"], func(o, s, i): o.leader = s if i == 0 else o.get_parent().get_child(i - 1), 3)
	sizes = [1]
	case("its own child", "part", "none", [], ["seen", "position"], func(o, _s, _i): o.part = Node3D.new(); o.add_child(o.part), 3)
	sizes = [3, 300]
	# In a real scene, where Godot decides the order.
	for place in 4:
		for removed in [false, true]:
			var a: Array = await in_scene(false, place, removed)
			var b: Array = await in_scene(true, place, removed)
			result("in the scene, shield at %d, removal %s" % [place, removed], a, b)
	print("semantics: %d failed" % failed)

func result(title: String, a: Array, b: Array) -> void:
	if str(a[0]) != str(b[0]): failed += 1
	print("%s  %s%s" % ["same " if str(a[0]) == str(b[0]) else "WRONG", title, b[1]])
	if str(a[0]) != str(b[0]): print("   normal %s\n   batch  %s" % [a[0], b[0]])

var other: Node
var sizes := [3, 300]

func case(title: String, object: String, shared: String, shared_values: Array, values: Array, prepare := Callable(), steps := 1, between := Callable()) -> void:
	for n in sizes:
		for merge in [true, false]:
			var a := play_case(false, n, merge, object, shared, shared_values, values, prepare, steps, between)
			var b := play_case(true, n, merge, object, shared, shared_values, values, prepare, steps, between)
			result("%s, %d objects, merge %s" % [title, n, merge], a, b)

func play_case(batched: bool, n: int, merge: bool, object: String, shared: String, shared_values: Array, values: Array, prepare: Callable, steps: int, between: Callable) -> Array:
	var holder := Node3D.new(); root.add_child(holder)
	var s = load("res://vm_tests/cases/shared_%s.cgd" % shared).new(); root.add_child(s)
	if s.has_method("setup"): s.setup()
	for i in n:
		var o = load("res://vm_tests/cases/object_%s.cgd" % object).new(); o.shared = s; holder.add_child(o); o.set_process(false)
		if prepare.is_valid(): prepare.call(o, s, i)
	var batch := ECSScriptBatch.new(); holder.add_sibling(batch); batch.merge_smallest = merge
	var note := ""
	if batched and not batch.take_over(holder.get_children()): note = "  (refused: %s)" % batch.get_failure()
	for step in steps:
		if between.is_valid(): between.call(holder, step)
		# After a stop, the batch still owes the nodes one turn.
		if batched and (batch.is_active() or batch.has_pending()): batch.step(0.1)
		else:
			for o in holder.get_children():
				if is_instance_valid(o): o._process(0.1)
	if batched and note == "":
		note = "  (%d of %d steps redone%s)" % [batch.get_timings().redone_steps, steps, "" if batch.is_active() else ", then stopped"]
	var all := []
	for value in shared_values: all.append(s.get(value))
	if other: all.append(other.total)
	for value in values:
		for o in holder.get_children(): all.append(o.get_child_count() if value == "child_count" else o.get(value))
	batch.free(); holder.free(); s.free()
	if other: other.free(); other = null
	return [all, note]

# Two groups of enemies with a shield that starts before, between or after them.
func in_scene(batched: bool, place: int, removed: bool) -> Array:
	var player = load("res://vm_tests/cases/shared_player.cgd").new(); player.setup(); player.limit = -1; root.add_child(player)
	var holder := Node3D.new(); root.add_child(holder)
	for i in 3:
		var o = load("res://vm_tests/cases/object_player.cgd").new(); o.shared = player; holder.add_child(o)
	var enemies := holder.get_children()
	var batch := ECSScriptBatch.new(); holder.add_sibling(batch)
	var shield = load("res://vm_tests/cases/shield.cgd").new(); shield.shared = player
	if place < 3: holder.add_child(shield); holder.move_child(shield, place)
	else: root.add_child(shield)
	var note := ""
	if batched and not batch.take_over(enemies): note = "  (refused: %s)" % batch.get_failure()
	for i in 4:
		player.shielded = false
		if removed and i == 2: enemies[1].free()
		await process_frame
	var all := [player.health, player.hits]
	for o in enemies:
		if is_instance_valid(o): all.append([o.steps, o.position])
	if batched and note == "": note = "  (%s)" % ("batch" if batch.is_active() else "stopped")
	batch.free(); holder.free(); player.free()
	if is_instance_valid(shield): shield.free()
	return [all, note]

# What is drawn: a large object next to small ones, a parent that moves after the
# batch, and an object that is hidden. Compares pictures of the two versions.
func looks() -> void:
	game.free()
	var camera := Camera3D.new(); root.add_child(camera); camera.position = Vector3(0, 0, 14); camera.current = true
	for title in ["large", "parent", "hidden", "plain", "moved", "turned", "child", "new child", "skewed"]:
		var pictures := []
		for batched in [false, true]:
			var holder := Node3D.new(); root.add_child(holder)
			for i in 3:
				var o = load("res://vm_tests/cases/mesh.cgd").new(); o.mesh = BoxMesh.new(); holder.add_child(o)
				o.mesh = holder.get_child(0).mesh; o.position = Vector3(i * 3 - 3, 0, 0)
				if title == "child":
					var part := MeshInstance3D.new(); part.mesh = holder.get_child(0).mesh; part.position.y = 2.0; o.add_child(part)
			if title == "large":
				for o in holder.get_children(): o.position = Vector3(-26, 0, 0)
				holder.get_child(2).scale = Vector3.ONE * 20.0
			var batch := ECSScriptBatch.new(); holder.add_sibling(batch)
			if batched and not batch.take_over(holder.get_children()): print("refused: ", batch.get_failure())
			for i in 3: await process_frame
			if title == "parent": holder.position.x = 5.0
			var middle: Node3D = holder.get_child(1)
			if title == "hidden": middle.hide()
			# Changed after the batch ran, so it must still be in this picture.
			if title == "moved": middle.position.y = 2.0
			if title == "turned": middle.look_at(Vector3(3, 4, 5)); middle.scale *= 1.5
			if title == "child": middle.get_child(0).position.y = -2.0
			if title == "new child":
				var added := MeshInstance3D.new(); added.mesh = SphereMesh.new(); added.position.y = 2.0; middle.add_child(added)
			if title == "skewed": middle.transform.basis = Basis(Vector3(1, 0, 0), Vector3(1, 1, 0), Vector3(0, 0, 1))
			await RenderingServer.frame_post_draw
			pictures.append(root.get_texture().get_image())
			batch.free(); holder.free()
		var different := 0; var covered := 0
		for x in range(0, pictures[0].get_width(), 3):
			for y in range(0, pictures[0].get_height(), 3):
				if pictures[0].get_pixel(x, y) != pictures[1].get_pixel(x, y): different += 1
				if pictures[0].get_pixel(x, y) != pictures[0].get_pixel(pictures[0].get_width() - 1, 0): covered += 1
		print("%s  picture '%s': %d of %d compared pixels differ, %d covered" % ["same " if different == 0 else "WRONG", title, different, (pictures[0].get_width() / 3 + 1) * (pictures[0].get_height() / 3 + 1), covered])

# Every way in which something outside of the batch can use one of its objects. Each
# answer and the final state must be the same as without the batch.
func outside() -> void:
	var ways := {
		"get a variable": func(o): return o.value,
		"get()": func(o): return [o.get("steps"), o.get("position"), o.get_indexed("position:x")],
		"set a variable": func(o): o.value += 0.25,
		"set()": func(o): o.set("value", 3.0); o.set_indexed("position:y", 2.0),
		"call": func(o): return o.bump(2.0),
		"call()": func(o): return o.call("bump", 3.0),
		"a function that calls others": func(o): return o.describe(),
		"position": func(o): return o.position,
		"rotation": func(o): return [o.rotation, o.rotation_degrees, o.quaternion],
		"basis": func(o): return [o.basis, o.scale, o.transform],
		"global": func(o): return [o.global_position, o.global_transform, o.to_global(Vector3.ONE)],
		"a child's place": func(o): return [o.get_child(0).global_position, o.get_child(0).position],
		"a grandchild's place": func(o): return o.get_child(0).get_child(0).global_transform,
		"move": func(o): o.position += Vector3(0, 1, 0),
		"translate": func(o): o.translate(Vector3(0.5, 0, 0)),
		"turn": func(o): o.rotate_y(0.3),
		"turn by value": func(o): o.rotation.x = 0.1,
		"look at": func(o): o.look_at(o.position + Vector3(1, 0, 2)),
		"set the transform": func(o): o.transform = Transform3D(Basis(Vector3.UP, 0.4), Vector3(1, 2, 3)),
		"set the global place": func(o): o.global_position = Vector3(4, 5, 6),
		"scale": func(o): o.scale = Vector3(1, 2, 1),
		"quaternion": func(o): o.quaternion = Quaternion(Vector3.UP, 0.7),
		"inst_to_dict": func(o): return [inst_to_dict(o).steps, inst_to_dict(o).value],
		"duplicate": func(o):
			var copy: Node3D = o.duplicate(); var all := [copy.position, copy.rotation, copy.steps]; copy.free(); return all,
		"a scene file": func(o):
			var scene := PackedScene.new(); scene.pack(o); var copy := scene.instantiate(); var all := [copy.position, copy.rotation]; copy.free(); return all,
		"a stored function": func(o): return o.stored.call(),
		"a signal": func(o): o.pinged.emit(4.0); return o.value,
		"a native binding": func(o): return Callable(o, "get_position").call(),
		"the shared object keeps it": func(o): o.shared.unused = int(o.position.x); return o.shared.unused,
	}
	# These end the batch, but not the right result.
	var ending := {
		"move a child": func(o): o.get_child(0).position.y += 1.0; return o.get_child(0).global_position,
		"add a child": func(o): o.add_child(Node3D.new()); return o.get_child(-1).global_position,
		"rotation order": func(o): o.rotation_order = EULER_ORDER_XYZ; return o.basis,
		"top level": func(o): o.top_level = true; return o.global_position,
		"skew": func(o): o.transform.basis = Basis(Vector3(1, 0, 0), Vector3(1, 1, 0), Vector3(0, 0, 1)),
		"no script": func(o): o.set_script(null); return [o.position, o.rotation],
		"another script": func(o): o.set_script(load("res://vm_tests/cases/mesh.cgd") if o is MeshInstance3D else load("res://vm_tests/cases/shield.cgd")); return o.position,
		"other parent": func(o): var parent = o.get_parent(); parent.remove_child(o); parent.add_child(o); return o.global_position,
		"other reference": func(o): var s = o.shared; o.shared = null; o.shared = s.get_parent().get_child(-1) if s.get_parent().get_child(-1) is CaseSharedNone else s; return o.steps,
	}
	for list in [ways, ending]:
		for title in list:
			var use_it := func(objects: Array, step: int, answers: Array) -> void:
				if step in [3, 4]: answers.append(list[title].call(objects[1]))
			var a := play_outside(false, 5, 7, use_it); var b := play_outside(true, 5, 7, use_it)
			if list == ways and not b[2]: failed += 1; print("WRONG  the batch stopped")
			result(title, a, b)
	# Everything mixed. Objects that nothing asked for must be right at the end too.
	for amount in [1, 20, 300]:
		var use_many := func(objects: Array, step: int, answers: Array) -> void:
			var dice := RandomNumberGenerator.new(); dice.seed = step
			for i in amount: answers.append(ways.values()[dice.randi() % ways.size()].call(objects[dice.randi() % objects.size()]))
		var a := play_outside(false, 300, 60, use_many); var b := play_outside(true, 300, 60, use_many)
		if not b[2]: failed += 1; print("WRONG  the batch stopped")
		result("%d random uses in each of 60 steps, 300 objects" % amount, a, b)
	# Other steps of the engine on the same objects, with the real frame loop.
	result("_physics_process on the same objects, and a tween", await in_steps(false), await in_steps(true))
	result("two batches that read each other", in_pairs(false), in_pairs(true))
	print("outside: %d failed" % failed)

func new_outside(holder: Node, shared: Node, i: int) -> Node3D:
	var o = load("res://vm_tests/cases/object_outside.cgd").new(); o.shared = shared; o.speed = 1.0 + i * 0.1
	o.position = Vector3(i, 0, 0); var child := Node3D.new(); child.position = Vector3(0, 1, 0); o.add_child(child)
	var below := MeshInstance3D.new(); below.position = Vector3(0.5, 0, 0); child.add_child(below); below.owner = o; child.owner = o
	holder.add_child(o); o.prepare(); return o

func play_outside(batched: bool, n: int, steps: int, use_it: Callable) -> Array:
	var holder := Node3D.new(); root.add_child(holder); holder.position = Vector3(10, 0, 0); holder.rotation.y = 0.5
	var shared = load("res://vm_tests/cases/shared_none.cgd").new(); root.add_child(shared)
	for i in n: new_outside(holder, shared, i).set_process(false)
	var objects := holder.get_children()
	var batch := ECSScriptBatch.new(); holder.add_sibling(batch); var note := ""
	if batched and not batch.take_over(objects): note = "  (refused: %s)" % batch.get_failure()
	var answers := []; var most := 0
	for step in steps:
		use_it.call(objects, step, answers)
		if batched and (batch.is_active() or batch.has_pending()):
			batch.step(0.1); most = maxi(most, batch.get_timings().used_outside)
		else:
			for o in holder.get_children():
				if o.has_method("bump"): o._process(0.1)
	var still := batch.is_active()
	if batched and note == "": note = "  (%s, %d handed over at most)" % ["batch" if still else "stopped", most]
	for o in objects: answers.append([o.transform, o.rotation, o.global_transform, o.get("steps"), o.get("value")])
	batch.free(); holder.free(); shared.free()
	return [answers, note, still]

func in_pairs(batched: bool) -> Array:
	var holders := []; var batches := []; var note := ""
	for h in 2:
		var holder := Node3D.new(); root.add_child(holder); holders.append(holder)
		for i in 50:
			var o = load("res://vm_tests/cases/object_pair.cgd").new(); o.position.x = i + h * 100; holder.add_child(o); o.set_process(false)
	for h in 2:
		for o in holders[h].get_children(): o.other = holders[1 - h].get_child(7)
	for h in 2:
		var batch := ECSScriptBatch.new(); holders[h].add_sibling(batch); batches.append(batch)
		if batched and not batch.take_over(holders[h].get_children()): note = "  (refused: %s)" % batch.get_failure()
	for step in 40:
		for h in 2:
			if batched and batches[h].is_active(): batches[h].step(0.1)
			else:
				for o in holders[h].get_children(): o._process(0.1)
	if batched and note == "": note = "  (%s)" % ("batches" if batches[0].is_active() and batches[1].is_active() else "stopped")
	var all := []
	for h in 2:
		for o in holders[h].get_children(): all.append([o.seen, o.speed, o.position])
	for node in batches + holders: node.free()
	return [all, note]

func in_steps(batched: bool) -> Array:
	game.set_process(false)
	var holder := Node3D.new(); root.add_child(holder)
	var shared = load("res://vm_tests/cases/shared_none.cgd").new(); root.add_child(shared)
	for i in 5:
		var o := new_outside(holder, shared, i); o.fixed_delta = true; o.set_physics_process(true)
	var objects := holder.get_children()
	var batch := ECSScriptBatch.new(); holder.add_sibling(batch); var note := ""
	if batched and not batch.take_over(objects): note = "  (refused: %s)" % batch.get_failure()
	var tween := create_tween(); tween.tween_property(objects[2], "position:z", 5.0, 0.05); tween.set_process_mode(Tween.TWEEN_PROCESS_PHYSICS)
	var from: int = objects[0].ticks
	while objects[0].ticks < from + 20: await physics_frame
	var all := []
	# How many frames fit between two ticks is up to the clock, so compare per frame and per tick.
	for o in objects: all.append([o.ticks - from, o.position.y, o.position.z, is_equal_approx(o.value, 1.0 + o.steps * 0.5), o.steps == objects[0].steps, o.steps > 0])
	if batched and note == "": note = "  (%s)" % ("batch" if batch.is_active() else "stopped")
	batch.free(); holder.free(); shared.free()
	return [all, note]

# What it costs when other scripts use a part of the objects in every step.
func used() -> void:
	for n in [1000, 5000]:
		for part in [0, 1, 10, 50, 100]:
			var line := "%d objects, %3d%% used from outside:" % [n, part]
			for batched in [false, true]:
				var holder := Node3D.new(); root.add_child(holder)
				var shared = load("res://vm_tests/cases/shared_none.cgd").new(); root.add_child(shared)
				for i in n: new_outside(holder, shared, i).set_process(false)
				var objects := holder.get_children(); var batch := ECSScriptBatch.new(); holder.add_sibling(batch)
				if batched and not batch.take_over(objects): print("refused: ", batch.get_failure())
				var times := []; var sum := 0.0; var amount: int = n * part / 100
				for step in 120:
					var start := Time.get_ticks_usec()
					for i in amount: sum += objects[i].position.x + objects[i].value
					var middle := Time.get_ticks_usec()
					if batched: batch.step(0.016)
					else:
						for o in objects: o._process(0.016)
					var end := Time.get_ticks_usec()
					times.append([end - start, middle - start])
				times.sort(); var m: Array = times[60]
				line += "  %s %.2f ms (%.2f ms of it for reading)" % ["batch" if batched else "normal", m[0] / 1000.0, m[1] / 1000.0]
				batch.free(); holder.free(); shared.free()
			print(line)
