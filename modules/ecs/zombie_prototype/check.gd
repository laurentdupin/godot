extends SceneTree
# Test run without a keyboard: compares the versions, measures them, and saves pictures.
#   godot --path . --script check.gd -- [report] [exact] [language] [semantics] [loops] [loop_speed] [outside] [members] [frames] [review] [spawn] [looks] [used] [crowd] [compare] [measure] [shots] [bot]
const NAMES := ["scripts  ", "batch VM ", "C by hand"]
const NORMAL := 0
const BATCH := 1
const PACKED := 2
const LOOPS := {
	"the sign of zero": "position.x = 0.0 * -1.0; for (int i : range(2)) { position.z *= -1.0; }",
	"for": "for (int i = 0; i < number; i++) { a += i * 2; }",
	"for, declared outside": "int i = 2; for (i = 5; i > number - 4; i--) { a += i; } a += i * 100;",
	"for without a condition": "for (int i = 0; ; i += 3) { if (i > number * 2) { break; } a += i; }",
	"for that never runs": "for (int i = 9; i < 3; i++) { a += 1; } a += 7;",
	"a loop variable that the body changes": "for (int i = 0; i < 12; i++) { a += i; if (i == number) { i += 4; } }",
	"range": "for (int i : range(number)) { a += i; } for (int i : range(2, number)) { a += i * 10; }",
	"range with steps": "for (int i : range(number, -5, -2)) { a = a * 3 + i; } for (int i : range(-3, 9, 4)) { a += i; }",
	"range with steps only known while running": "for (int i : range(0, number - 3, number - 4)) { a = a * 2 + i + 1; }",
	"range variable that the body changes": "for (int i : range(6)) { i += number; a = a * 2 + i; }",
	"range limits that the body changes": "int end = number; for (int i : range(end)) { end = 0; a += i + 1; } a += end;",
	"a number": "for (int i : number) { a += i + 1; }",
	"an array": "for (float v : shared.values) { x += v; if (x > number) { break; } }",
	"an array of vectors": "for (Vector2 p : shared.points) { x += p.x * p.y; if (p.x > number) { continue; } x += 0.5; }",
	"the size of an array": "for (int i = 0; i < shared.values.size(); i++) { x += shared.values[i] * i; }",
	"while": "while (a < number * 3) { a += 2; }",
	"while with &&": "while (a < 10 && x < number) { a += 1; x += 0.75; }",
	"while true": "while (true) { a += 1; if (a > number) { break; } x += 0.1; }",
	"break": "for (int i : range(10)) { if (i == number) { break; } a += 1; } a += 50;",
	"continue": "for (int i = 0; i < 8; i++) { if (i == number) { continue; } if (i < 2) { x += 1.0; continue; } a += i; }",
	"break and continue in one if": "for (int i = 0; i < 8; i++) { if (i == number) { break; } else if (i == 2) { continue; } else { a += 1; } a += 10; }",
	"return": "for (int i = 0; i < 8; i++) { if (i == number) { return; } a += 1; } a += 100;",
	"nested": "for (int i = 0; i < number; i++) { for (int j = i; j < 4; j++) { a += i * j + 1; } x += 0.5; }",
	"nested with break and continue": "for (int i = 0; i < 5; i++) { for (int j = 0; j < 5; j++) { if (j == number) { break; } if (j == i) { continue; } a += j; } if (i > number) { break; } a += 10; }",
	"return from a nested loop": "for (int i = 0; i < 5; i++) { int k = 0; while (true) { k += 1; if (i * k > number) { return; } if (k > 3) { break; } a += k; } a += 100; }",
	"three deep": "for (int i = 0; i < 3; i++) { for (int j : range(number)) { int k = 0; while (k < j) { k++; if (k == 3) { continue; } a += i + j * k; } } }",
	"a variable that starts at 0 in each turn": "for (int i = 0; i < number; i++) { int t; float u; t += i; u += 0.5; a += t; x += u; }",
	"a value from the turn before": "int before = -1; for (int i = 0; i < number; i++) { a += before; before = i * i; }",
	"a function with a loop": "for (int i = 0; i < 3; i++) { a += count_up(i, number); } a += count_up(number, 4);",
	"a variable of the object": "for (int i = 0; i < number; i++) { steps += 1; position.x += 0.1 * steps; }",
	"a shared total": "for (int i = 0; i < number; i++) { shared.total += i; a += shared.total; }",
	"a shared sum": "for (int i = 0; i < number; i++) { shared.sum = shared.sum * 0.5 + i + number; }",
	"only the last one stays": "for (int i = 0; i < number; i++) { shared.total = number * 10 + i; }",
	"counting in an array": "for (int i = 0; i < number; i++) { shared.counts[i] += 1; shared.counts[i + 1] += number; }",
	"adding vectors to an array": "for (int i = 0; i < number; i++) { shared.points[i] += Vector2(0.1, x + 0.3 * number); }",
	"changing the array of the loop": "for (float v : shared.values) { shared.values[number] = shared.values[number] * 0.5 + v; x += v; }",
	"the smallest value": "for (int i = 0; i < number; i++) { float d = absf(number * 1.5 - i * 2.0); if (d < shared.best) { shared.best = d; shared.best_owner = self; } }",
	"the smallest value, found before the loop": "float best = shared.best; for (int i = 0; i < 3; i++) { if (absf(number - i) < best) { shared.best = absf(number - i); } }",
	"an index outside of an array": "int i = number; while (shared.counts[i] == 0) { i += 1; } a = i;",
	"something the batch cannot do": "for (int i = 0; i < number; i++) { a += 1; if (a + steps > 7) { a += str(a).length(); } }",
	"something the batch can never do": "for (int i = 0; i < 2; i++) { a += str(a + number).length(); }",
}
var game: ECSScene

# A scene for one test. `step()` runs all of its nodes once, one by one or in batches.
func new_scene(batched: bool, merge := true, minimum := 1) -> ECSScene:
	var scene := ECSScene.new(); scene.minimum_batch_size = minimum; scene.batching = batched
	scene.set_merge_smallest(merge); root.add_child(scene); return scene

func batches(scene: ECSScene) -> Array: return scene.get_status().filter(func(e): return e.batch)

func redone_steps(scene: ECSScene) -> int:
	var all := 0
	for entry in batches(scene): all += entry.timings.redone_steps
	return all

func reasons(scene: ECSScene) -> String:
	return ", ".join(scene.get_status().filter(func(e): return not e.batch).map(func(e): return "%d normal: %s" % [e.count, e.reason]).slice(0, 3))

func note_of(scene: ECSScene) -> String:
	if not scene.batching: return ""
	var again := redone_steps(scene); var why := reasons(scene)
	return "  (%d in %d batches, %d meshes drawn together%s%s)" % [batches(scene).reduce(func(sum, e): return sum + e.count, 0), batches(scene).size(), batches(scene).reduce(func(sum, e): return sum + e.timings.drawn_together, 0), ", %d steps redone" % again if again else "", "; " + why if why else ""]

# How many objects ran in a batch after each step, and how many steps were done again.
var history := []

func seen(scenes: Array) -> void:
	var entry := [0, 0]
	for scene in scenes:
		if not is_instance_valid(scene): continue
		for e in batches(scene): entry[0] += e.count; entry[1] += e.timings.redone_steps
	history.append(entry)

# What the batches did. The same result alone does not tell whether a batch was tested.
#   batch: always from the start      late: from some later step     normal: never
#   returns: stopped, and came back   stops: stopped for good        redone: some steps were undone
func behaviour() -> String:
	var counts := history.map(func(e): return e[0]);
	var first := 0
	while first < counts.size() and counts[first] == 0: first += 1
	if first == counts.size(): return "normal"
	var result := "batch" if first <= 1 else "late"
	if 0 in counts.slice(first): result = "returns" if counts[-1] > 0 else "stops"
	return result + (" redone" if history.any(func(e): return e[1] > 0) else "")

# The engine checks its batches in debug builds. The result can still be right when that fails.
class Listener extends Logger:
	var found := 0
	func _log_error(_function, _file, _line, code, rationale, _notify, _type, _traces) -> void:
		var text: String = rationale if rationale else code # Some errors only have the second one.
		if text.begins_with("A batch ran ") or text.begins_with("ECSScene: ") or text.begins_with("A node in an ECSScene "): found += 1
var listener := Listener.new()

func _initialize() -> void:
	OS.add_logger(listener)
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
	if "loops" in a: loops()
	if "loop_speed" in a: loop_speed()
	if "outside" in a: await outside()
	if "members" in a: await members()
	if "frames" in a: await frames()
	if "review" in a: await review()
	if "spawn" in a: await spawn()
	if "used" in a: used()
	if "looks" in a: await looks()
	if "compare" in a: compare()
	if "crowd" in a: await crowd()
	if "shots" in a: await shots()
	if "measure" in a: await measure()
	if "bot" in a: await bot()
	if listener.found: failed += 1; print("WRONG  the engine found %d mistakes in batches" % listener.found)
	if failed: print("FAILED: %d" % failed)
	quit(1 if failed else 0)

func use(version: int, state: PackedFloat32Array) -> void:
	game.version = version
	game._show_zombies(state)

func report() -> void:
	for merge in [true, false]:
		game.set_merge_smallest(merge); use(BATCH, game._new_state(5000)); game.step(0.0)
		print("merge %s\n%s" % [merge, batches(game)[0].report])
	game.set_merge_smallest(true)

# Runs zombie.cgd with the normal VM and with the batch VM, from the same start and
# with the shooting, the kills and the bites. Every value must be the same bit for bit.
func exact() -> void:
	for merge in [true, false]:
		game.set_merge_smallest(merge)
		for n in [1, 255, 256, 257, 3000]:
			var first := play(NORMAL, n)
			var second := play(BATCH, n)
			var at := first_difference(first, second)
			if at >= 0: failed += 1
			print("%d zombies, merge %s: %s (%d kills, %d steps redone)" % [n, merge, "IDENTICAL after 900 steps" if at < 0 else "DIFFERENT from step %d: %s / %s" % [at + 1, first[at].slice(0, 5), second[at].slice(0, 5)], second[-1][1], redone])
	game.set_merge_smallest(true)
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
	game.minimum_batch_size = 1; use(version, state)
	var result := []
	for step in 900:
		var delta := 0.011 + 0.002 * (step % 5)
		if step % 40 == 0: game.player.health = 100.0
		game.player.test_move = Vector2(cos(step * 0.02), sin(step * 0.03))
		game.player._process(delta)
		game.horde._process(delta)
		game.step(delta) # Only the zombies are still processing.
		var entry := [game.player.health, game.horde.kills, game.horde._new_distance, game.horde._new_closest.get_index(), hash(game.horde._new_count), hash(game.horde._new_sum)]
		if step % 30 == 29:
			entry.append(hash(game.horde.save_state()))
			var turns := PackedVector3Array()
			for z in game.horde.get_children(): turns.append(z.rotation)
			entry.append(hash(turns))
		result.append(entry)
	if version == BATCH:
		redone = redone_steps(game)
		if batches(game).size() != 1 or batches(game)[0].count != n: failed += 1; print("WRONG  not all in one batch: ", game.get_status())
	return result

# The C version was written by hand and rounds differently, so it only comes close.
func compare() -> void:
	game.set_process(false); game.player.set_process(false); game.horde.set_process(false)
	game.player.position = Vector3(3, 0, 5)
	var state: PackedFloat32Array = game._new_state(5000)
	use(BATCH, state)
	game.packed_zombies.load_native(state)
	for s in 600:
		game.player.health = 0.0 # Nobody shoots.
		game.horde._process(0.016)
		game.step(0.016)
		game.packed_zombies.step_native(0.016, 3, 5, 0, Horde.PUSH, Horde.SPAWN_DISTANCE)
		if s in [0, 59, 299, 599]:
			var x: PackedFloat32Array = game.horde.save_state(); var y: PackedFloat32Array = game.packed_zombies.save_native()
			var d := []
			for i in range(0, x.size(), 4): d.append(Vector2(x[i] - y[i], x[i + 1] - y[i + 1]).length())
			d.sort()
			print("step %d: position difference median %.5f m, 99%% below %.5f m, worst %.5f m" % [s + 1, d[2500], d[4950], d[4999]])
	resume()

func resume() -> void:
	game.minimum_batch_size = 16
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
					var timings: Dictionary = batches(game)[0].timings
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
			if at >= 0: failed += 1
			print("test script, %d objects, merge %s: %s" % [n, merge, "IDENTICAL after 500 steps" if at < 0 else "DIFFERENT from step %d" % (at + 1)])
	var scene := new_scene(true)
	var node := Node3D.new(); node.set_script(load("res://vm_tests/unsupported.cgd")); scene.add_child(node)
	scene.step(0.016); scene.step(0.016)
	if batches(scene) or node.position.x <= 0.0: failed += 1; print("WRONG  the unsupported script did not run normally")
	print("unsupported script: still running %s%s" % [node.position.x > 0.0, note_of(scene)])
	scene.free()

func play_test(batched: bool, n: int, merge: bool) -> Array:
	seed(5)
	var holder := new_scene(batched, merge)
	var shared: Node3D = load("res://vm_tests/shared.cgd").new(); root.add_child(shared); shared.position = Vector3(1, 2, 3)
	var health: Node3D = load("res://vm_tests/health.cgd").new(); root.add_child(health)
	for i in n:
		var object: Node3D = load("res://vm_tests/object.cgd").new()
		object.kind = i % 3; object.energy = randf(); object.shared = shared; object.health = health; object.awake = i % 7 != 0
		object.position = Vector3(randf(), randf(), randf()); holder.add_child(object)
	var result := []
	var times := []
	for step in 500:
		var start := Time.get_ticks_usec()
		holder.step(0.016)
		times.append((Time.get_ticks_usec() - start) / 1000.0)
		var entry := [shared.total, shared.largest, shared.largest_owner.get_index() if shared.largest_owner else -1, shared.sum_of_positions, shared.running, health.health, hash(shared.counts), hash(shared.values), hash(shared.points)]
		var own := []
		for object in holder.get_children(): own.append([object.steps, object.awake, object.energy, object.drift, object.position, object.rotation])
		entry.append(hash(own)); result.append(entry)
	if n > 1: print("test script, %d objects, %s: %.3f ms per step, %s" % [n, "batch VM" if batched else "normal VM", median(times), note_of(holder)])
	holder.free(); shared.free(); health.free()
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
		print("crowd of 5000, %s: frame %.2f ms, script %.3f ms" % [NAMES[version], median(frames), batches(game)[0].timings.script if version == BATCH else 0.0])
	game.player.speed = 9.0

# Short scripts where doing things in another order gives another result. The batch
# may refuse a script, but it may never accept one and give a different result.
var failed := 0

func semantics() -> void:
	case("one bullet for everyone", "batch", "ammo", "ammo", ["ammo"], ["ammo"])
	case("a signal changes the caller", "batch redone", "cb", "cb", ["health"], ["cheers", "killed"], func(o, s, _i): s.died.connect(o.on_died))
	case("one call reads what another wrote", "batch", "score", "score", ["points"], [], func(o, s, i):
		if i == 0: other = load("res://vm_tests/cases/shared_display.cgd").new(); other.score = s; root.add_child(other)
		o.display = other)
	case("the previous best value", "batch", "best", "best", ["best", "previous_best"], [], func(o, _s, i): o.distance = 10.0 - i)
	case("return of a call without a result", "batch", "ret", "none", [], ["velocity"])
	case("a condition that changes", "batch", "tern", "none", [], ["result", "enabled"])
	case("a condition that changes, with &&", "batch", "and", "none", [], ["calls", "enabled"])
	case("an argument that changes", "normal", "order", "none", [], ["result", "value"])
	case("two variables, one array", "normal", "alias", "alias", ["observed", "first"], [])
	print("(the next errors are part of the test)")
	case("an index outside of an array", "batch redone", "items", "items", ["consumed"], ["health"], func(o, _s, i): o.index = i * 2)
	case("division by zero in another branch", "batch", "div", "none", [], ["value"], func(o, _s, i): o.distance = i)
	case("a rare branch the batch cannot run", "batch redone", "rare", "none", [], ["steps", "value", "child_count"], Callable(), 6)
	case("a signal in the middle of a step", "batch redone", "player", "player", ["health", "hits", "log"], ["steps", "position"], Callable(), 6)
	case("a signal removes an object", "batch redone", "player", "player", ["health", "hits", "log"], ["steps", "position"], func(o, s, i):
		if i == 2: s.hit.connect(o.free), 6)
	case("an object is removed between steps", "batch", "player", "player", ["health", "hits"], ["steps", "position"], func(_o, s, _i): s.limit = -1, 6, func(h, step): if step == 2: h.get_child(1).free())
	case("a value changed from outside", "batch", "player", "player", ["health", "hits"], ["steps"], func(_o, s, _i): s.limit = -1, 6, func(h, step): if step == 3: h.get_child(0).shared.shielded = true)
	case("each follows the one before", "normal", "chain", "none", [], ["position"], func(o, s, i): o.leader = s if i == 0 else o.get_parent().get_child(i - 1), 3)
	sizes = [1]
	case("its own child", "normal", "part", "none", [], ["seen", "position"], func(o, _s, _i): o.part = Node3D.new(); o.add_child(o.part), 3)
	sizes = [3, 300]
	# In a real scene, where Godot decides the order.
	for place in 4:
		for removed in [false, true]:
			var a: Array = await in_scene(false, place, removed)
			var b: Array = await in_scene(true, place, removed)
			result("in the scene, shield at %d, removal %s" % [place, removed], a, b, "batch")
	print("semantics: %d failed" % failed)

func result(title: String, a: Array, b: Array, expected: String) -> void:
	var did := behaviour(); history = []
	if a.is_empty() or b.is_empty(): failed += 1; print("WRONG  %s stopped with an error" % title); return
	var same := str(a[0]) == str(b[0]) and var_to_bytes(a[0]) == var_to_bytes(b[0])
	if not same or did != expected: failed += 1
	print("%s  %s  [%s]%s" % ["same " if same and did == expected else "WRONG", title, did, b[1]])
	if did != expected: print("   the batches should have been: %s" % expected)
	if not same: print("   normal %s\n   batch  %s" % [a[0], b[0]])

var other: Node
var sizes := [3, 300]

func case(title: String, expected: String, object: String, shared: String, shared_values: Array, values: Array, prepare := Callable(), steps := 1, between := Callable()) -> void:
	for n in sizes:
		for merge in [true, false]:
			var a := play_case(false, n, merge, object, shared, shared_values, values, prepare, steps, between)
			var b := play_case(true, n, merge, object, shared, shared_values, values, prepare, steps, between)
			result("%s, %d objects, merge %s" % [title, n, merge], a, b, expected)

func play_case(batched: bool, n: int, merge: bool, object: String, shared: String, shared_values: Array, values: Array, prepare: Callable, steps: int, between: Callable) -> Array:
	var holder := new_scene(batched, merge)
	var s = load("res://vm_tests/cases/shared_%s.cgd" % shared).new(); root.add_child(s)
	if s.has_method("setup"): s.setup()
	for i in n:
		var o = load("res://vm_tests/cases/object_%s.cgd" % object).new(); o.shared = s; holder.add_child(o)
		if prepare.is_valid(): prepare.call(o, s, i)
	for step in steps:
		if between.is_valid(): between.call(holder, step)
		holder.step(0.1)
		if batched: seen([holder])
	var note := note_of(holder)
	var all := []
	for value in shared_values: all.append(s.get(value))
	if other: all.append(other.total)
	for value in values:
		for o in holder.get_children(): all.append(o.get_child_count() if value == "child_count" else o.get(value))
	holder.free(); s.free()
	if other: other.free(); other = null
	return [all, note]

# Two groups of enemies with a shield that starts before, between or after them.
func in_scene(batched: bool, place: int, removed: bool) -> Array:
	var player = load("res://vm_tests/cases/shared_player.cgd").new(); player.setup(); player.limit = -1; root.add_child(player)
	var holder := new_scene(batched)
	for i in 3:
		var o = load("res://vm_tests/cases/object_player.cgd").new(); o.shared = player; holder.add_child(o)
	var enemies := holder.get_children()
	var shield = load("res://vm_tests/cases/shield.cgd").new(); shield.shared = player
	if place < 3: holder.add_child(shield); holder.move_child(shield, place)
	else: root.add_child(shield)
	for i in 4:
		player.shielded = false
		if removed and i == 2: enemies[1].free()
		await process_frame
		if batched: seen([holder])
	var all := [player.health, player.hits]
	for o in enemies:
		if is_instance_valid(o): all.append([o.steps, o.position])
	var note := note_of(holder)
	holder.free(); player.free()
	if is_instance_valid(shield): shield.free()
	return [all, note]

# What is drawn: a large object next to small ones, a parent that moves after the
# batch, and an object that is hidden. Compares pictures of the two versions.
# To run a few tests again: `only=shield`.
func left_out(title: String) -> bool:
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("only="): return not argument.get_slice("=", 1) in title
	return false

func different_pixels(a: Image, b: Image, rounding := 0.0) -> int:
	if a.get_size() == b.get_size() and a.get_data() == b.get_data(): return 0
	var count := 0
	for x in a.get_width():
		for y in a.get_height():
			var from := a.get_pixel(x, y); var to := b.get_pixel(x, y)
			if from != to and maxf(maxf(absf(from.r - to.r), absf(from.g - to.g)), absf(from.b - to.b)) > rounding: count += 1
	return count if rounding > 0.0 else maxi(count, 1)

func covered_pixels(a: Image) -> int:
	var count := 0; var empty := a.get_pixel(a.get_width() - 1, 0)
	for x in range(0, a.get_width(), 3):
		for y in range(0, a.get_height(), 3):
			if a.get_pixel(x, y) != empty: count += 1
	return count

const TOGETHER := {
	"child": 6, "hidden child": 6, "shown again": 6, "new child": 4, "added": 4, "removed": 2, "child has its own batch": 9,
	"skewed": 2, "transparent later": 2, "uneven scale": 1, "visibility parent": 1, "visibility parent after a read": 1, "visibility parent goes": 2, "visibility parent again": 1,
	"transparent": 0, "material becomes transparent": 0, "material gets a pass": 0, "shader code changes": 0, "shader replaced": 0, "render mode changes": 0,
	"matrix in fragment": 0, "matrix in a function": 0, "matrix in a macro": 0, "matrix in an include": 0, "unknown render mode": 0,
}

func looks() -> void:
	game.free()
	var camera := Camera3D.new(); root.add_child(camera); camera.position = Vector3(0, 0, 14); camera.current = true
	var sun := DirectionalLight3D.new(); root.add_child(sun); sun.rotation = Vector3(-0.7, 0.4, 0)
	var glass := StandardMaterial3D.new(); glass.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA; glass.albedo_color = Color(1, 0, 0, 0.4)
	var paint := StandardMaterial3D.new(); paint.albedo_color = Color(0.1, 0.8, 0.2)
	var shader := Shader.new(); shader.code = "shader_type spatial; instance uniform float glow = 0.3; /* instance */ uniform vec3 tint = vec3(1.0);\nvoid fragment() { ALBEDO = tint * glow; }"
	var glowing := ShaderMaterial.new(); glowing.shader = shader
	var titles := ["large", "parent", "hidden", "plain", "moved", "turned", "child", "new child", "skewed", "hidden child", "shown again", "other mesh", "other material", "transparent", "transparent later", "removed", "added", "uneven scale", "lamp", "label", "instance parameter", "changed parameter", "changed tint", "layers", "material becomes transparent", "material gets a pass", "surface material changes", "shader code changes", "shader replaced", "render mode changes", "child has its own batch", "visibility parent", "visibility parent after a read", "visibility parent goes", "visibility parent again", "matrix in a varying", "matrix in fragment", "matrix in a function", "matrix in a macro", "matrix in an include", "matrix in vertex", "unknown render mode"]
	# How many meshes the batch draws together at the moment of the picture. What is not
	# listed is all of them. The Mobile and Compatibility renderers draw each by itself.
	var matrix := "vec3(fract(%s[3].x * 0.3 + 0.2), 0.5, 0.1)"
	var codes := {
		"matrix in a varying": "varying mat4 place;\nvoid vertex() { place = MODEL_MATRIX; }\nvoid fragment() { ALBEDO = " + matrix % "place" + "; }",
		"matrix in fragment": "void fragment() { ALBEDO = " + matrix % "MODEL_MATRIX" + "; }",
		"matrix in a function": "vec3 paint(mat4 place) { return " + matrix % "place" + "; }\nvoid fragment() { ALBEDO = paint(MODEL_MATRIX); }",
		"matrix in a macro": "#define PLACE MODEL_MATRIX\nvoid fragment() { ALBEDO = " + matrix % "PLACE" + "; }",
		"matrix in an include": "#include \"res://vm_tests/review/place.gdshaderinc\"\nvoid fragment() { ALBEDO = " + matrix % "PLACE" + "; }",
		"matrix in vertex": "void vertex() { VERTEX += vec3(0.0, sin((MODEL_MATRIX * vec4(VERTEX, 1.0)).x), 0.0); }\nvoid fragment() { ALBEDO = vec3(0.1, 0.5, 0.9); }",
		"unknown render mode": "render_mode shadow_to_opacity;\nvoid fragment() { ALBEDO = vec3(0.1, 0.5, 0.9); }",
	}
	# In these, a wrong order of drawing is visible.
	var behind := ["transparent", "material becomes transparent", "material gets a pass", "shader code changes", "shader replaced", "render mode changes"]
	for title in titles:
		if left_out(title): continue
		var pictures := []; var note := ""; var drawn := 0
		for batched in [false, true]:
			var holder := new_scene(batched); var box := BoxMesh.new()
			glowing.set_shader_parameter("tint", Vector3.ONE)
			var changing := StandardMaterial3D.new(); changing.albedo_color = Color(0.2, 0.4, 1, 0.5)
			var own_box := BoxMesh.new(); own_box.material = StandardMaterial3D.new()
			var code := "shader_type spatial;\nvoid fragment() { ALBEDO = abs(NORMAL); }"
			var coded := ShaderMaterial.new(); coded.shader = Shader.new(); coded.shader.code = code
			if title in codes: coded.shader.code = "shader_type spatial;\n" + codes[title]
			for i in 3:
				var o = load("res://vm_tests/cases/mesh.cgd").new(); o.mesh = box
				if title in codes: o.material_override = coded
				o.position = Vector3(i * 3 - 3, 0, 0); holder.add_child(o)
				if title in ["child", "hidden child", "shown again"]:
					var part := MeshInstance3D.new(); part.mesh = box; part.position.y = 2.0; o.add_child(part)
					if title == "shown again": part.hide()
				if title == "transparent": o.material_override = glass
				if title in behind: o.position = Vector3(i * 0.5, 0, -i * 1.5); o.rotation = Vector3(0.3 * i, 0.5 * i, 0)
				if title == "uneven scale": o.scale = Vector3(1, 1 + i, 1); o.rotation = Vector3(0.5, 0.5, 0)
				if title == "lamp":
					var lamp := OmniLight3D.new(); lamp.position = Vector3(0, 0, 2); lamp.light_energy = 2.0 + i; lamp.light_color = Color(1, 0.3 * i, 0); o.add_child(lamp)
				if title == "label":
					var label := Label3D.new(); label.text = "Number %d" % i; label.position = Vector3(0, 1.5, 0); o.add_child(label)
				if title in ["material becomes transparent", "material gets a pass"]: o.material_override = changing
				if title == "surface material changes": o.mesh = own_box
				if title in ["shader code changes", "shader replaced", "render mode changes"]: o.material_override = coded
				if title == "child has its own batch":
					for c in 3: var part = load("res://vm_tests/cases/mesh.cgd").new(); part.mesh = box; part.position = Vector3(0, 1.5 + c, 0); part.scale = Vector3.ONE * 0.5; part.speed = 0.0; part.process_priority = 1; o.add_child(part)
				if title in ["instance parameter", "changed parameter", "changed tint"]:
					o.material_override = glowing
					if i > 0: o.set_instance_shader_parameter("glow", 0.3 + i * 0.3)
			if title == "large":
				for o in holder.get_children(): o.position = Vector3(-26, 0, 0)
				holder.get_child(2).scale = Vector3.ONE * 20.0
			for o in holder.get_children(): o.speed = 1.0
			for i in 3: await process_frame
			# Both versions must be at the same place, whatever the time between frames was.
			for o in holder.get_children(): o.speed = 0.0; o.position.x = (o.get_index() * 3 - 3 if not title in behind else o.get_index() * 0.5) if title != "large" else -26
			await process_frame
			if title == "parent": holder.position.x = 5.0
			var middle: Node3D = holder.get_child(1)
			if title == "hidden": middle.hide()
			# Changed after the batch ran, so it must still be in this picture.
			if title == "moved": middle.position.y = 2.0
			if title == "turned": middle.look_at(Vector3(3, 4, 5)); middle.scale *= 1.5
			if title == "child": middle.get_child(0).position.y = -2.0
			if title == "hidden child": middle.get_child(0).hide()
			if title == "shown again": middle.get_child(0).show()
			if title == "new child":
				var added := MeshInstance3D.new(); added.mesh = SphereMesh.new(); added.position.y = 2.0; middle.add_child(added)
			if title == "skewed": middle.transform.basis = Basis(Vector3(1, 0, 0), Vector3(1, 1, 0), Vector3(0, 0, 1))
			if title == "other mesh": middle.mesh = SphereMesh.new()
			if title == "other material": middle.material_override = paint
			if title == "transparent later": middle.transparency = 0.5
			if title == "removed": middle.free()
			if title == "added":
				var more = load("res://vm_tests/cases/mesh.cgd").new(); more.mesh = box; more.position = Vector3(0, 3, 0); holder.add_child(more); holder.move_child(more, 1)
			if title == "changed parameter": middle.set_instance_shader_parameter("glow", 0.1)
			if title == "changed tint": glowing.set_shader_parameter("tint", Vector3(1, 0, 0.5))
			if title == "material becomes transparent": changing.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
			if title == "material gets a pass":
				var outline := StandardMaterial3D.new(); outline.grow = true; outline.grow_amount = 0.2; outline.cull_mode = BaseMaterial3D.CULL_FRONT; changing.next_pass = outline
			if title == "surface material changes": own_box.material = paint
			if title == "shader code changes": coded.shader.code = code.replace("abs(NORMAL)", "vec3(fract(NODE_POSITION_WORLD.x * 0.37), 0.5, 0.1)")
			if title == "shader replaced": coded.shader = Shader.new(); coded.shader.code = code.replace("ALBEDO", "ALPHA = 0.4; ALBEDO")
			if title == "render mode changes": coded.shader.code = code.replace("spatial;", "spatial; render_mode depth_test_disabled;")
			if title == "child has its own batch":
				for o in holder.get_children(): o.position.y = -1.0; o.rotation.z = 0.3 * o.get_index()
			if title == "visibility parent": middle.visibility_parent = middle.get_path_to(holder.get_child(0))
			if title.begins_with("visibility parent "):
				# The nearest one hides what depends on it when it is close enough. Reading the
				# place first gives the object its values back, so only the drawing is still shared.
				var first: MeshInstance3D = holder.get_child(0); first.visibility_range_begin = 5.0
				var parent := middle.get_path_to(first)
				if title != "visibility parent after a read": middle.visibility_parent = parent
				if title != "visibility parent after a read": await process_frame; await process_frame
				middle.position.y += middle.position.x + 1.0
				if title == "visibility parent after a read": middle.visibility_parent = parent
				else: middle.visibility_parent = NodePath()
				if title == "visibility parent again": middle.position.y += 0.5; middle.visibility_parent = parent
			if title == "layers": middle.layers = 2; camera.cull_mask = 1
			await RenderingServer.frame_post_draw
			if batched: drawn = batches(holder).reduce(func(sum, e): return sum + e.timings.drawn_together, 0)
			pictures.append(root.get_texture().get_image()); note = note_of(holder)
			camera.cull_mask = 0xFFFFF; holder.free()
		# Several lamps on one object are added up in any order by the Mobile renderer. Two
		# normal scenes then differ by one step of 255 as well.
		var rounding := 1.5 / 255.0 if title == "lamp" and RenderingServer.get_current_rendering_method() == "mobile" else 0.0
		var different := different_pixels(pictures[0], pictures[1], rounding); var covered := covered_pixels(pictures[0])
		var expected: int = TOGETHER.get(title, 3) if RenderingServer.get_current_rendering_method() == "forward_plus" else 0
		if drawn != expected: failed += 1; print("WRONG  '%s' draws %d together, not %d" % [title, drawn, expected])
		if different:
			failed += 1
			for i in 2: pictures[i].save_png("user://%s_%s.png" % [title.replace(" ", "_"), ["normal", "batch"][i]])
		print("%s  picture '%s': %d of %d pixels differ, %d of every ninth covered%s" % ["same " if different == 0 else "WRONG", title, different, pictures[0].get_width() * pictures[0].get_height(), covered, note])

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
		"the sign of zero": func(o): o.position.x = 0.0; o.speed = -0.0; o.shared.unused = 0,
		"the shared object keeps it": func(o): o.shared.unused = int(o.position.x); return o.shared.unused,
	}
	# These once ended the batch.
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
			if title != "other reference" and not b[2]: failed += 1; print("WRONG  the batch stopped")
			result(title, a, b, "batch")
	# Everything mixed. Objects that nothing asked for must be right at the end too.
	for amount in [1, 20, 300]:
		var use_many := func(objects: Array, step: int, answers: Array) -> void:
			var dice := RandomNumberGenerator.new(); dice.seed = step
			for i in amount: answers.append(ways.values()[dice.randi() % ways.size()].call(objects[dice.randi() % objects.size()]))
		var a := play_outside(false, 300, 60, use_many); var b := play_outside(true, 300, 60, use_many)
		if not b[2]: failed += 1; print("WRONG  the batch stopped")
		result("%d random uses in each of 60 steps, 300 objects" % amount, a, b, "batch")
	# Other steps of the engine on the same objects, with the real frame loop.
	result("_physics_process on the same objects, and a tween", await in_steps(false), await in_steps(true), "batch")
	result("two batches that read each other", in_pairs(false), in_pairs(true), "batch")
	print("outside: %d failed" % failed)

func new_outside(holder: Node, shared: Node, i: int) -> Node3D:
	var o = load("res://vm_tests/cases/object_outside.cgd").new(); o.shared = shared; o.speed = 1.0 + i * 0.1
	o.position = Vector3(i, 0, 0); var child := Node3D.new(); child.position = Vector3(0, 1, 0); o.add_child(child)
	var below := MeshInstance3D.new(); below.position = Vector3(0.5, 0, 0); child.add_child(below); below.owner = o; child.owner = o
	holder.add_child(o); o.prepare(); return o

func play_outside(batched: bool, n: int, steps: int, use_it: Callable) -> Array:
	var holder := new_scene(batched); holder.position = Vector3(10, 0, 0); holder.rotation.y = 0.5
	var shared = load("res://vm_tests/cases/shared_none.cgd").new(); root.add_child(shared)
	for i in n: new_outside(holder, shared, i)
	var objects := holder.get_children()
	var answers := []; var most := 0
	for step in steps:
		use_it.call(objects, step, answers)
		holder.step(0.1)
		if batched: seen([holder])
		for entry in batches(holder): most = maxi(most, entry.timings.used_outside)
	var still := batches(holder).size() > 0
	var note := note_of(holder) + ("  %d handed over at most" % most if batched else "")
	for o in objects: answers.append([o.transform, o.rotation, o.global_transform, o.get("steps"), o.get("value")])
	holder.free(); shared.free()
	return [answers, note, still]

func in_pairs(batched: bool) -> Array:
	var holders := [new_scene(batched), new_scene(batched)]
	for h in 2:
		for i in 50:
			var o = load("res://vm_tests/cases/object_pair.cgd").new(); o.position.x = i + h * 100; holders[h].add_child(o)
	for h in 2:
		for o in holders[h].get_children(): o.other = holders[1 - h].get_child(7)
	for step in 40:
		for h in 2: holders[h].step(0.1)
		if batched: seen(holders)
	var note := note_of(holders[0]) + note_of(holders[1]); var all := []
	for h in 2:
		for o in holders[h].get_children(): all.append([o.seen, o.speed, o.position])
	for node in holders: node.free()
	return [all, note]

func in_steps(batched: bool) -> Array:
	game.set_process(false)
	var holder := new_scene(batched)
	var shared = load("res://vm_tests/cases/shared_none.cgd").new(); root.add_child(shared)
	for i in 5:
		var o := new_outside(holder, shared, i); o.fixed_delta = true; o.set_physics_process(true)
	var objects := holder.get_children()
	var tween := create_tween(); tween.tween_property(objects[2], "position:z", 5.0, 0.05); tween.set_process_mode(Tween.TWEEN_PROCESS_PHYSICS)
	var from: int = objects[0].ticks
	while objects[0].ticks < from + 20:
		await physics_frame
		if batched: seen([holder])
	var all := []
	# How many frames fit between two ticks is up to the clock, so compare per frame and per tick.
	for o in objects: all.append([o.ticks - from, o.position.y, o.position.z, is_equal_approx(o.value, 1.0 + o.steps * 0.5), o.steps == objects[0].steps, o.steps > 0])
	var note := note_of(holder)
	holder.free(); shared.free()
	return [all, note]

# Objects that come, go and change places, all at random. After every step all values
# must be the same, and so must the sum that depends on the order of the objects.
func members(real := false) -> void:
	var numbers := {"seed": 1, "count": 40}
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("seed=") or argument.begins_with("count="): numbers[argument.get_slice("=", 0)] = int(argument.get_slice("=", 1))
	if real: check_fixed_time()
	var in_batches := 0; var of := 0
	for i in numbers.count:
		var value: int = numbers.seed * 1000 + i; var amount: int = [6, 30, 300][i % 3]
		var a := await play_members(false, value, amount, i % 2 == 0, real); var b := await play_members(true, value, amount, i % 2 == 0, real)
		in_batches += b[1]; of += b[2]
		for step in a[0].size():
			if a[0][step] != b[0][step]:
				failed += 1; print("WRONG  members %d, %d objects, step %d, after %s" % [value, amount, step, a[3][step]]); break
	# This comparison must fail: the objects start in another order.
	var first := await play_members(false, 1, 30, true); shapes.reverse(); var second := await play_members(true, 2, 30, true); shapes.reverse()
	if first[0] == second[0]: failed += 1; print("WRONG  the comparison finds no difference")
	if in_batches * 5 < of * 4: failed += 1; print("WRONG  too few objects ran in a batch")
	print("members: %d failed. %d of %d turns of objects ran in a batch" % [failed, in_batches, of])
	if real: return
	for removed in [false, true]:
		result("queue_free with the real frame loop, removal %s" % removed, await members_in_frames(false, removed), await members_in_frames(true, removed), "batch")
	for what in ["a scene in a scene", "freed in a frame", "switched in a frame", "freed before", "tree paused", "inner scene removed"]:
		result(what, await whole_scene(false, what), await whole_scene(true, what), "batch")

# The same through the frame loop of the engine, with the changes made during a frame.
#   godot --headless --fixed-fps 60 --path . --script check.gd -- frames seed=1 count=20
func frames() -> void: await members(true)

func check_fixed_time() -> void:
	if not is_equal_approx(root.get_process_delta_time(), 1.0 / 60.0): failed += 1; print("WRONG  start this with --fixed-fps 60")

# What the batches do, where that is not "batch".
const REVIEWED := {
	# The code is made again, or the objects run by themselves, after the change.
	"holder loses its script": "returns", "holder gets another script": "stops", "holder gets another layout": "returns", "reference changes": "returns", "level goes as its batch stops": "returns",
	"holder gets another function": "returns", "holder gets another constant": "returns", "holder gets a getter": "returns", "holder gets a signal": "returns", "holder is reloaded": "returns", "own script is reloaded": "returns",
	"level is disabled": "returns", # Nothing runs for a while.
	"holder is reloaded without its file": "stops",
	"all recycled before the others, from a script": "returns", # Then none of them has a turn.
	"getter is not called": "normal", "getter appears later": "stops",
	"soldiers start later": "stops", "one soldier starts later": "stops", # At the end none of them processes, or they are not neighbours.
}

# One test for each point of the second review, and of the third.
func review() -> void:
	check_fixed_time()
	for what in ["holder loses its script", "holder gets another script", "holder gets another layout", "reference changes", "engine properties", "getter is not called", "getter appears later",
			"squads and soldiers", "squads start later", "squads come later", "soldiers start later", "one soldier starts later", "shield starts in a frame", "shield starts by its parent", "disabled attacker starts in a frame", "pause ends in a frame",
			"own _set and _get", "numbers", "script replaced in a frame", "freed in a frame", "read by a debugger",
			# The third review.
			"holder gets another function", "holder gets another constant", "holder gets a getter", "holder gets a signal", "holder is reloaded", "holder is reloaded without its file", "own script is reloaded",
			"level goes as its batch stops", "shield starts internally", "internal processing of an object", "level is disabled", "level has another priority", "an object is interpolated", "a sprite starts to play",
			# The fourth review.
			"recycled before the others", "all recycled before the others", "recycled to another place", "replaced before the others", "recycled at its own turn",
			"marker gets a script that listens", "mesh gets a script that listens", "mesh gets a script that listens late", "marker is told about moves", "marker is told about own moves", "object is told about moves", "script that listens is reloaded", "mesh is no longer told about moves"]:
		for early in [true, false]:
			if left_out(what): continue
			result("%s, %s" % [what, "from a script" if early else "between frames"], await play_review(false, what, early), await play_review(true, what, early), REVIEWED.get("%s, %s" % [what, "from a script" if early else "between frames"], REVIEWED.get(what, "batch")))

func play_review(batched: bool, what: String, in_frame: bool) -> Array:
	var dir := "res://vm_tests/review/"
	var shared = load(dir + "shared.gd").new(); root.add_child(shared)
	var controller = load(dir + "controller.gd").new(); shared.add_child(controller); shared.controller = controller
	var settings = load(dir + "settings.gd").new(); shared.add_child(settings); controller.settings = settings
	var actor := Actor.new(); actor.process_priority = -5; actor.process_mode = Node.PROCESS_MODE_ALWAYS; root.add_child(actor)
	var scene := new_scene(batched, true, 4); var getter = load(dir + "getter.gd").new(); shared.add_child(getter); getter.position.x = 0.5
	var faster = load(dir + "settings.gd").new(); faster.speed = 7.0; shared.add_child(faster)
	var all := []; var objects := []; var kind := "follow"; var shield: Node3D; var amount := 20; var extra := []
	if what.begins_with("getter") or what == "engine properties": kind = "reads_property"
	if "squad" in what or "soldier" in what: kind = "squad"
	if "shield" in what or "attacker" in what or "pause" in what: kind = "attacker"
	if "_set" in what: kind = "hears"
	if what == "numbers": kind = "numbers"
	if what == "a sprite starts to play": kind = "sprite"
	if "recycled" in what or "replaced before" in what or " told " in what or "listens" in what: kind = "alone"
	# A group of its own that runs before all others, still on the main thread.
	if "before the others" in what or what == "recycled to another place":
		actor.process_thread_group = Node.PROCESS_THREAD_GROUP_MAIN_THREAD; actor.process_thread_group_order = -1
	if what in ["holder gets another function", "holder gets another constant", "holder gets a getter", "holder gets a signal", "holder is reloaded", "holder is reloaded without its file", "own script is reloaded"]: kind = "calls"
	# Scripts with a file of their own, which can change.
	var files := []
	if "reloaded" in what and not "listens" in what:
		for name in ["controller", "calls"]:
			var path := "user://%s_%d_%d.gd" % [name, OS.get_process_id(), loop_scripts]; loop_scripts += 1; files.append(path)
			write(path, FileAccess.get_file_as_string(dir + name + ".gd").replace("class_name ReviewController\n", ""))
		controller.set_script(load(files[0])); controller.settings = settings
	var reload := func(path: String, from: String, to: String, with_file: bool):
		var script: GDScript = load(path); var text := script.source_code.replace(from, to)
		if with_file: write(path, text)
		script.source_code = text; script.reload(true)
	var pictures := SpriteFrames.new(); pictures.add_animation("walk"); pictures.set_animation_speed("walk", 30.0)
	for i in 6: pictures.add_frame("walk", PlaceholderTexture2D.new())
	var asked := [0]; var level: Node3D = scene
	var plain := GDScript.new(); plain.source_code = FileAccess.get_file_as_string(dir + "tracker.gd").get_slice("func ", 0); plain.reload()
	if "level" in what: level = Node3D.new(); scene.add_child(level)
	var levels := []
	for i in amount:
		var o = load(files[1] if files else dir + kind + ".gd").new(); o.number = i
		if "shared" in o: o.shared = shared
		if kind == "reads_property":
			o.plain = settings; o.target = getter
		if kind == "sprite": o.sprite_frames = pictures
		if " told " in what or "listens" in what:
			var below: Node3D = MeshInstance3D.new() if "mesh" in what or "reloaded" in what else Marker3D.new(); below.position = Vector3(0.5, i, 0); o.add_child(below)
			if "reloaded" in what and i in [3, 11]: below.set_script(plain)
		if kind == "numbers": o.step = i % 3 - 1; o.distance = i % 4 - 1.0
		objects.append(o)
		if kind == "squad":
			for n in 10:
				var soldier = load(dir + "soldier.gd").new(); soldier.number = i * 10 + n; soldier.shared = shared; soldier.mesh = shapes[0]; soldier.position.x = n; soldier.process_priority = 1; o.add_child(soldier)
				if what == "soldiers start later" or (what == "one soldier starts later" and n == 3): soldier.set_process(false)
				extra.append(soldier)
		if i == 8 and kind == "attacker":
			shield = load(dir + "shield.gd").new(); shield.shared = shared; shield.process_mode = Node.PROCESS_MODE_DISABLED
			if what == "shield starts by its parent" or what == "pause ends in a frame": shield.process_mode = Node.PROCESS_MODE_WHEN_PAUSED
	if what in ["engine properties", "getter appears later"]: getter.set_script(null)
	for o in objects: level.add_child(o)
	if shield: scene.add_child(shield); scene.move_child(shield, 8); extra.append(shield)
	if what == "soldiers start later" or what == "one soldier starts later":
		for soldier in extra: soldier.set_process(what == "one soldier starts later" and soldier.number % 10 != 3)
	if what == "squads start later": for o in objects: o.set_process(false)
	if what == "disabled attacker starts in a frame": objects[12].process_mode = Node.PROCESS_MODE_DISABLED
	if what == "an object is interpolated": for o in objects + [scene]: o.physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_OFF
	if what == "pause ends in a frame" or what == "shield starts by its parent": scene.process_mode = Node.PROCESS_MODE_ALWAYS
	var listen := func(step: int):
		for i in [3, 11]:
			var below = objects[i].get_child(0)
			if step in [9, 14]: below.set_script(load(dir + "tracker.gd")); below.set_notify_transform(true); below.set_notify_local_transform(true)
			if step in [12, 17]: all.append([below.heard, below.places]); below.set_script(null); below.set_notify_transform("mesh" in what); below.set_notify_local_transform(false)
	var change := func(step: int):
		match what:
			"holder gets another function", "holder gets another constant", "holder gets a getter", "holder gets a signal":
				var name: String = {"holder gets another function": "method", "holder gets another constant": "constant", "holder gets a getter": "getter", "holder gets a signal": "signal"}[what]
				if step == 9: controller.set_script(load(dir + "controller_" + name + ".gd")); controller.settings = settings; if name == "signal": controller.asked.connect(func(number): asked[0] += number)
				if step == 17: controller.set_script(load(dir + "controller.gd")); controller.settings = settings
			"holder is reloaded", "holder is reloaded without its file":
				if step == 9: reload.call(files[0], "number * FACTOR", "number * FACTOR * 2.0 + 0.5", what == "holder is reloaded")
			"own script is reloaded":
				if step == 9: reload.call(files[1], "* delta", "* delta * 3.0", true)
			"level goes as its batch stops":
				# The batch notices the first line when it runs, and stops. `after` then frees the level.
				if step == 9: controller.settings = faster
			"internal processing of an object":
				if step == 9: objects[6].set_process_internal(true)
				if step == 15: objects[6].set_process_internal(false)
			"level is disabled":
				if step == 9: level.process_mode = Node.PROCESS_MODE_DISABLED
				if step == 15: level.process_mode = Node.PROCESS_MODE_INHERIT
			"a sprite starts to play":
				if step == 9: objects[6].play("walk"); objects[7].play("walk")
				if step == 18: objects[6].stop()
				all.append([objects[6].frame, objects[7].frame, objects[8].frame])
			"recycled before the others", "recycled at its own turn":
				if step in [6, 7, 9, 12]: for i in [0, 7, 19]: var o = objects[i]; scene.remove_child(o); scene.add_child(o); scene.move_child(o, i)
			"all recycled before the others":
				if step in [6, 7, 12]: for o in objects: scene.remove_child(o); scene.add_child(o)
			"recycled to another place":
				if step % 5 == 1: var o = objects[step % 20]; scene.remove_child(o); scene.add_child(o); scene.move_child(o, (step * 7) % 20)
			"replaced before the others":
				# The old one goes last. Godot skips a new node that gets the memory of a removed one, so that would be up to chance.
				if step in [6, 9, 12]:
					var old = objects[7]; var o = load(dir + "alone.gd").new(); o.number = 100 + step; objects[7] = o; scene.add_child(o); scene.move_child(o, 7); old.free()
			"marker gets a script that listens", "mesh gets a script that listens": listen.call(step)
			"script that listens is reloaded":
				if step == 9: plain.source_code = FileAccess.get_file_as_string(dir + "tracker.gd"); plain.reload(true)
				if step == 20: for i in [3, 11]: all.append([objects[i].get_child(0).heard, objects[i].get_child(0).places])
			"marker is told about moves":
				if step == 9: objects[6].get_child(0).set_notify_transform(true)
			"marker is told about own moves":
				if step == 9: objects[6].get_child(0).set_notify_local_transform(true)
			"object is told about moves":
				if step == 9: objects[6].set_notify_transform(true); objects[7].position; objects[7].set_notify_local_transform(true)
			"mesh is no longer told about moves":
				if step == 9: objects[6].get_child(0).set_notify_transform(false)
			"an object is interpolated":
				if step == 9: physics_interpolation = true; objects[6].physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_ON
			"level has another priority":
				if step == 9: for o in objects.slice(0, 10): o.process_priority = 2
			"holder loses its script":
				if step == 5: controller.set_script(null)
				if step == 7: controller.set_script(load(dir + "controller.gd")); controller.settings = settings
			"engine properties", "getter appears later":
				settings.position.y = step * 0.5; shared.position.x = step
				if step == 5 and what == "getter appears later": getter.set_script(load(dir + "getter.gd"))
			"holder gets another script":
				if step == 5: controller.set_script(load(dir + "controller_changed.gd")); controller.settings = settings
			"holder gets another layout":
				# The old value is where the new one was. Then the reference would look unchanged.
				if step == 5: controller.set_script(load(dir + "controller_other.gd")); controller.previous = settings; controller.settings = faster
			"reference changes":
				if step == 5: controller.settings = faster
			"soldiers start later", "one soldier starts later":
				if step == 6: for soldier in extra: soldier.set_process(true)
				if step == 12: for soldier in extra: soldier.set_process(soldier.number % 2 == 0)
				if step == 16: for soldier in extra: soldier.set_process(false)
			"squads start later":
				if step == 6: for o in objects: o.set_process(true)
				if step == 12: for o in objects: o.set_process(o.number % 5 != 0)
			"squads come later":
				if step % 6 == 3:
					var o = load(dir + "squad.gd").new(); o.number = 50 + step; objects.append(o)
					for n in 6: var soldier = load(dir + "soldier.gd").new(); soldier.number = 500 + step * 10 + n; soldier.shared = shared; soldier.mesh = shapes[0]; soldier.process_priority = 1; o.add_child(soldier); extra.append(soldier)
					scene.add_child(o); scene.move_child(o, step)
			"shield starts internally":
				# Runs nothing, but has a turn in between the others.
				if step == 5: shield.set_process(false); shield.set_process_internal(true); shield.process_mode = Node.PROCESS_MODE_INHERIT
				if step == 12: shield.set_process_internal(false)
			"shield starts in a frame":
				if step == 5 or step == 15: shield.process_mode = Node.PROCESS_MODE_INHERIT
				if step == 10: shield.process_mode = Node.PROCESS_MODE_DISABLED
			"disabled attacker starts in a frame":
				if step % 5 == 0: objects[12].process_mode = Node.PROCESS_MODE_INHERIT if step % 10 == 0 else Node.PROCESS_MODE_DISABLED
			"pause ends in a frame", "shield starts by its parent":
				if step % 4 == 0: paused = not paused
			"script replaced in a frame":
				if step == 5: var old = objects[4]; old.set_script(load(dir + "attacker.gd")); old.shared = shared; old.number = 4; old.set_process(true)
			"freed in a frame":
				if step == 5: objects[4].free(); objects.remove_at(4)
			"read by a debugger":
				if step > 3: all.append(inst_to_dict(objects[step % objects.size()]).values().map(func(v): return v if typeof(v) != TYPE_OBJECT else 0)); all.append(objects[3].get_property_list().size())
	var most := 0
	var late := Actor.new(); late.process_priority = 5; root.add_child(late)
	var after := func(step: int):
		if what == "mesh gets a script that listens late": listen.call(step)
		if what != "level goes as its batch stops" or step != 9: return
		for o in objects: all.append([o.number, o.steps, o.position])
		level.free(); objects.clear()
		# Some of these are likely to be where the old one was in memory.
		for n in 60:
			var next := Node3D.new(); levels.append(next); scene.add_child(next)
			for i in 4: var o = load(dir + "follow.gd").new(); o.number = n * 10 + i; o.shared = shared; next.add_child(o); objects.append(o)
	await process_frame
	# A script that was refused is tried again later and later.
	for step in 48 if what.begins_with("holder gets a") else 24:
		late.action = func(): after.call(step)
		if in_frame: actor.action = func(): change.call(step)
		else: change.call(step)
		await process_frame
		all.append([shared.sum, shared.hits, shared.blocked, shared.protect, getter.calls if "calls" in getter else -1])
		if batched: seen([scene]); most = maxi(most, batches(scene).reduce(func(sum, e): return sum + e.count, 0))
		if step % 4 == 3:
			for o in objects + extra: all.append([o.number, o.steps, o.transform, o.global_transform])
	for o in objects: for name in ["heard", "total", "index"]: if name in o: all.append(o.get(name))
	paused = false; all.append(asked[0])
	if what == "an object is interpolated":
		if batched and not "physics interpolation" in reasons(scene): failed += 1; print("WRONG  the interpolated object is still in a batch")
		physics_interpolation = false
	# Nothing here hears the moves, except what an add-on written in C++ would. So look who has left.
	if batched and " told " in what and not reasons(scene).begins_with("%d normal" % (2 if "object" in what else 1)): failed += 1; print("WRONG  what listens is still in a batch")
	var why := reasons(scene)
	for node in [scene, shared, actor, late]: node.free()
	for path in files: DirAccess.remove_absolute(path)
	return [all, "  (at most %d in batches%s)" % [most, "; " + why if why else ""] if batched else ""]

func write(path: String, text: String) -> void:
	var file := FileAccess.open(path, FileAccess.WRITE); file.store_string(text); file.close()

func new_member(shared: Node, number: int, health: float) -> Node3D:
	var o = load("res://vm_tests/cases/object_member.cgd").new(); o.shared = shared; o.number = number; o.health = health; o.mesh = shapes[number % 2]
	var child := Node3D.new(); child.position.y = 1.0; o.add_child(child); return o

var shapes := [BoxMesh.new(), SphereMesh.new()]

func play_members(batched: bool, value: int, amount: int, merge: bool, real := false) -> Array:
	var scene := new_scene(batched, merge, 4); dice.seed = value
	var shared = load("res://vm_tests/cases/shared_loop.cgd").new(); root.add_child(shared); shared.setup()
	var age := 0.16 if real else 1.0 # A frame is 1/60 of a second, with --fixed-fps 60.
	var holders := [scene, Node3D.new()]; scene.add_child(holders[1]); var made := [0]
	for i in amount: scene.add_child(new_member(shared, made[0], dice.randf_range(0.5, 9.0) * age)); made[0] += 1
	var log := []; var done := []; var in_batches := 0; var of := 0
	var names: Array
	# The same random changes, between two steps or in the middle of a frame.
	var change := func(names: Array):
		for i in dice.randi_range(0, 3):
			var holder: Node3D = holders[0 if dice.randf() < 0.8 else 1]
			var all := holder.get_children().filter(func(o): return o is CaseObjectMember)
			var kind := dice.randi() % 19; names.append(kind); var roll := dice.randi(); var part := dice.randf()
			if kind < 4:
				for n in 1 + roll % 3: holder.add_child(new_member(shared, made[0], (0.5 + part * 9.0) * age)); made[0] += 1
				if kind == 3: holder.move_child(holder.get_child(-1), roll % holder.get_child_count())
				continue
			if all.is_empty(): continue
			var o: CaseObjectMember = all[roll % all.size()]
			match kind:
				4, 5: o.free()
				6: o.health = 0.0
				7: holder.move_child(o, dice.randi() % holder.get_child_count())
				8: o.visible = not o.visible
				9: o.set_process(not o.is_processing())
				10: o.process_mode = Node.PROCESS_MODE_DISABLED if o.process_mode == Node.PROCESS_MODE_INHERIT else Node.PROCESS_MODE_INHERIT
				11: o.process_priority = 1 - o.process_priority
				12: o.reparent(holders[dice.randi() % 2])
				13: o.mesh = shapes[dice.randi() % 2]
				14: o.get_child(0).position.x += part
				15: o.add_child(MeshInstance3D.new())
				16:
					var between = load("res://vm_tests/cases/object_other.cgd").new(); between.shared = shared; between.number = made[0]; made[0] += 1
					holder.add_child(between); holder.move_child(between, dice.randi() % holder.get_child_count())
				17:
					var number: int = o.number; o.set_script(load("res://vm_tests/cases/object_other.cgd")); o.shared = shared; o.number = number; o.set_process(true)
				18: o.position.x = part; o.scale = Vector3.ONE * (1.0 + part); o.rotation.x = part
	var actor := Actor.new(); actor.action = func(): pass; actor.process_priority = -5
	if real: root.add_child(actor); await process_frame
	for step in 60:
		names = []
		if real:
			actor.action = func(): change.call(names)
			await process_frame
		else:
			change.call(names)
			scene.step(0.1)
		var entry := [shared.sum, shared.best, shared.total, shared.best_owner.number if is_instance_valid(shared.best_owner) else -1]
		if batched:
			for line in scene.get_status(): of += line.count; in_batches += line.count if line.batch else 0
		for holder in holders:
			for o in holder.get_children():
				if o == holders[1]: continue
				# Reading the values takes them out of the batch, so not in every step.
				if step % 3 == 0 or o.is_queued_for_deletion(): entry.append([o.number, o.steps, o.transform, o.is_queued_for_deletion(), o.get_child(0).global_position if o.get_child_count() else 0])
		log.append(var_to_bytes(entry)); done.append(names)
		if not is_instance_valid(shared.best_owner) or shared.best_owner.is_queued_for_deletion(): shared.best_owner = null
		for holder in holders:
			for o in holder.get_children():
				if o.is_queued_for_deletion(): o.free()
	scene.free(); shared.free(); actor.free()
	return [log, in_batches, of, done]

# Something happens to the whole scene, from a node that runs in the middle of the frame.
class Actor extends Node:
	var action: Callable
	func _process(_delta): if action.is_valid(): action.call()

func whole_scene(batched: bool, what: String) -> Array:
	var shared = load("res://vm_tests/cases/shared_loop.cgd").new(); root.add_child(shared); shared.setup()
	var outer := new_scene(batched, true, 4); var inner := ECSScene.new(); inner.minimum_batch_size = 4; inner.batching = batched
	outer.add_child(inner)
	for i in 40: [outer, inner][i / 20].add_child(new_member(shared, i, 1000.0))
	var second := new_scene(batched, true, 4)
	for i in 20: second.add_child(new_member(shared, 100 + i, 1000.0))
	var frames := [0]; var actor := Actor.new(); var all := []; var note := ""
	actor.action = func():
		frames[0] += 1
		if frames[0] != 5: return
		match what:
			"freed in a frame": second.free()
			"switched in a frame": second.batching = not second.batching
			"freed before": outer.free()
			"tree paused": outer.process_mode = Node.PROCESS_MODE_DISABLED
			"inner scene removed": outer.remove_child(inner); second.add_child(inner)
	root.add_child(actor); root.move_child(actor, second.get_index())
	for frame in 12:
		await process_frame
		all.append([shared.sum, shared.total])
		if batched: seen([outer, inner, second])
		if frame == 3: note = note_of(outer) + note_of(inner) + note_of(second)
	for scene in [outer, second]:
		if is_instance_valid(scene): all.append(scene.find_children("*", "MeshInstance3D", true, false).map(func(o): return [o.number, o.steps]))
	for node in [outer, second, actor, shared]:
		if is_instance_valid(node): node.free()
	return [all, note]

func members_in_frames(batched: bool, removed: bool) -> Array:
	var scene := new_scene(batched, true, 4); var shared = load("res://vm_tests/cases/shared_loop.cgd").new(); root.add_child(shared); shared.setup()
	for i in 40: scene.add_child(new_member(shared, i, 1000.0))
	var all := []; var note := ""
	for frame in 30:
		# The time between frames differs, so only what does not depend on it is compared.
		for i in 3: scene.get_child((frame * 7 + i * 5) % scene.get_child_count()).health = -1.0
		if removed: scene.get_child(3).free()
		for i in 4: scene.add_child(new_member(shared, 100 + frame * 4 + i, 1000.0))
		await process_frame
		if batched: seen([scene])
		all.append([shared.sum, shared.total, scene.get_child_count()]); note = note_of(scene)
	for o in scene.get_children(): all.append([o.number, o.steps])
	scene.free(); shared.free(); return [all, note]

# What it costs when objects come and go in every frame.
func spawn() -> void:
	game.free()
	for amount in [0, 1, 20, 100]:
		var line := "5000 objects, %3d new and %3d gone in each frame:" % [amount, amount]
		for batched in [false, true]:
			var scene := new_scene(batched, true, 16); var shared = load("res://vm_tests/cases/shared_loop.cgd").new(); root.add_child(shared); shared.setup()
			for i in 5000: scene.add_child(new_member(shared, i, 1.0e6))
			var frames := []; var parts := []
			for frame in 220:
				for i in amount: scene.get_child((frame * 31 + i * 47) % 4000).health = -1.0; scene.add_child(new_member(shared, i, 1.0e6))
				var t := Time.get_ticks_usec(); await process_frame
				if frame < 20: continue
				frames.append((Time.get_ticks_usec() - t) / 1000.0)
				if batched and batches(scene).size() == 1: var m: Dictionary = batches(scene)[0].timings; parts.append(m.update)
			line += "  %s frame %.2f ms" % ["batch" if batched else "normal", median(frames)]
			if batched: line += " (%.2f ms of it for updating the batch)%s" % [median(parts), note_of(scene)]
			scene.free(); shared.free()
		print(line)

# What it costs when other scripts use a part of the objects in every step.
func used() -> void:
	for n in [1000, 5000]:
		for part in [0, 1, 10, 50, 100]:
			var line := "%d objects, %3d%% used from outside:" % [n, part]
			for batched in [false, true]:
				var holder := new_scene(batched)
				var shared = load("res://vm_tests/cases/shared_none.cgd").new(); root.add_child(shared)
				for i in n: new_outside(holder, shared, i)
				var objects := holder.get_children()
				var times := []; var sum := 0.0; var amount: int = n * part / 100
				for step in 120:
					var start := Time.get_ticks_usec()
					for i in amount: sum += objects[i].position.x + objects[i].value
					var middle := Time.get_ticks_usec()
					holder.step(0.016)
					var end := Time.get_ticks_usec()
					times.append([end - start, middle - start])
				times.sort(); var m: Array = times[60]
				line += "  %s %.2f ms (%.2f ms of it for reading)" % ["batch" if batched else "normal", m[0] / 1000.0, m[1] / 1000.0]
				holder.free(); shared.free()
			print(line)

# Writes a script for each loop, and then random scripts, and runs them both ways.
# After `loops`, "seed=5" and "count=300" choose the random ones.
func loops() -> void:
	var text := FileAccess.get_file_as_string("res://vm_tests/cases/object_loop.txt")
	var only := ""
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("only="): only = argument.trim_prefix("only=")
	for title in LOOPS:
		if only != "" and only != title: continue
		# Thousands of errors that are part of the test. Printing them takes minutes.
		Engine.print_error_messages = title != "an index outside of an array"
		for n in [1, 3, 300]:
			for merge in [true, false]:
				play_loop(title, text.replace("LOOP", LOOPS[title]), n, merge, true)
	Engine.print_error_messages = true
	var numbers := {"seed": 1, "count": 150}
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("seed=") or argument.begins_with("count="): numbers[argument.get_slice("=", 0)] = int(argument.get_slice("=", 1))
	for i in numbers.count:
		dice.seed = numbers.seed * 100000 + i
		play_loop("random script %d" % dice.seed, random_script(), [3, 256, 300][i % 3], i % 2 == 0, false)
	if tally[0] < numbers.count: failed += 1; print("WRONG  a random script did not run in a batch")
	print("loops: %d failed. Of %d random scripts, %d ran as a batch to the end, %d with steps redone, %d were refused" % [failed, numbers.count, tally[0], tally[1], tally[2]])

var tally := [0, 0, 0]
var loop_scripts := 0
var dice := RandomNumberGenerator.new()

# Loops with something that the batch leaves to the normal scripts. All others run in it.
const UNDONE := {"an index outside of an array": "4 of 4 steps redone", "something the batch cannot do": "3 of 4 steps redone", "something the batch can never do": "4 of 4 steps redone"}

func play_loop(title: String, source: String, n: int, merge: bool, show: bool) -> void:
	# Every process has its own files, so that several can run at once.
	var path := "user://loop_%d_%d.cgd" % [OS.get_process_id(), loop_scripts]; loop_scripts += 1
	var file := FileAccess.open(path, FileAccess.WRITE); file.store_string(source); file.close()
	var script = load(path); var results := []; var note := ""
	if not script or not script.can_instantiate(): failed += 1; print("WRONG  %s: the script has an error\n%s" % [title, source]); return
	for batched in [false, true]:
		var holder := new_scene(batched, merge)
		var shared = load("res://vm_tests/cases/shared_loop.cgd").new(); root.add_child(shared); shared.setup()
		for i in n:
			var o = script.new(); o.shared = shared; o.number = i % 6; o.position.x = i; holder.add_child(o)
		var all := []
		for step in 4:
			holder.step(0.1)
			all.append([shared.total, shared.sum, shared.best, shared.best_owner.get_index() if shared.best_owner else -1, shared.counts.duplicate(), shared.values.duplicate(), shared.points.duplicate()])
			for o in holder.get_children(): all.append([o.steps, o.a, o.x, o.position])
		var refused: bool = batched and batches(holder).is_empty()
		if refused: note = "refused: %s" % reasons(holder)
		if batched and not refused:
			var again := redone_steps(holder)
			note = "%d of 4 steps redone" % again if again else "batch"
			if not show: tally[1 if again else 0] += 1
		elif refused and not show: tally[2] += 1
		results.append(var_to_bytes(all)); holder.free(); shared.free()
	DirAccess.remove_absolute(path)
	if results[0] != results[1]: failed += 1; print("WRONG  %s, %d objects, merge %s (%s)\n%s" % [title, n, merge, note, source])
	elif show and note != UNDONE.get(title, "batch") and not (n < 300 and title == "something the batch cannot do"): failed += 1; print("WRONG  %s, %d objects, merge %s: %s" % [title, n, merge, note])
	elif show and n == 300 and merge: print("same   %s  (%s)" % [title, note])

func pick(list: Array): return list[dice.randi() % list.size()]

# What can be used at a place in the script: names of whole numbers and of other numbers.
func random_int(names: Array, deep := 2) -> String:
	if deep == 0 or dice.randf() < 0.4:
		return pick([str(dice.randi_range(-3, 6)), "number", "a", "steps", "shared.total", "shared.counts[%d]" % dice.randi_range(0, 7)] + names + names)
	var first := random_int(names, deep - 1); var second := random_int(names, deep - 1)
	return pick(["(%s + %s)", "(%s - %s)", "(%s * %s)", "mini(%s, %s)", "maxi(%s, %s)"]) % [first, second]

func random_float(names: Array, deep := 2) -> String:
	if deep == 0 or dice.randf() < 0.4:
		return pick([str(dice.randi_range(-8, 8) * 0.25), "x", "position.x", "shared.sum", "delta", "shared.values[%s]" % random_index(names), "float(%s)" % random_int(names, 0)])
	var first := random_float(names, deep - 1); var second := random_float(names, deep - 1)
	return pick(["(%s + %s)", "(%s - %s)", "(%s * %s)", "minf(%s, %s)"]) % [first, second]

func random_index(names: Array) -> String: return "clampi(%s, 0, 7)" % random_int(names, 1)

func random_condition(names: Array, deep := 1) -> String:
	if deep > 0 and dice.randf() < 0.3:
		return pick(["(%s && %s)", "(%s || %s)", "!(%s && %s)"]) % [random_condition(names, deep - 1), random_condition(names, deep - 1)]
	if dice.randf() < 0.7: return "%s %s %s" % [random_int(names, 1), pick(["<", ">", "==", "!=", "<=", ">="]), random_int(names, 1)]
	return "%s %s %s" % [random_float(names, 1), pick(["<", ">"]), random_float(names, 1)]

var next_name := 0

func random_block(names: Array, deep: int, in_loop: bool, result: String) -> String:
	var own := names.duplicate(); var text := ""
	for i in dice.randi_range(1, 4): text += random_statement(own, deep, in_loop, result)
	return "{ " + text + "}\n"

func random_statement(names: Array, deep: int, in_loop: bool, result: String) -> String:
	var roll := dice.randf(); var name := "v%d" % next_name; next_name += 1
	var limit := "clampi(%s, 0, 4)" % random_int(names, 1)
	if roll < 0.35 or deep == 0:
		if in_loop and dice.randf() < 0.12: return "if (%s) { %s; }\n" % [random_condition(names), pick(["break", "continue", "continue", "return" + result])]
		match dice.randi() % 11:
			0, 1: return "a = clampi(%s, -50, 50);\n" % random_int(names)
			2, 3: return "x = clampf(%s, -9.0, 9.0);\n" % random_float(names)
			4: return "steps += 1;\n"
			5: return "shared.total = clampi(%s, -99, 99);\n" % random_int(names)
			6: return "shared.sum = clampf(%s, -9.0, 9.0);\n" % random_float(names)
			7: return "shared.counts[%s] += %d;\n" % [random_index(names), dice.randi_range(-2, 3)]
			8: return "shared.values[%s] = clampf(%s, -9.0, 9.0);\n" % [random_index(names), random_float(names)]
			9: return "shared.points[%s] += Vector2(%s, 0.3);\n" % [random_index(names), "clampf(%s, -2.0, 2.0)" % random_float(names)]
			_: return "position.x = clampf(%s, -99.0, 99.0);\n" % random_float(names)
	if roll < 0.45:
		names.append(name)
		return pick(["int %s;\n" % name, "int %s = clampi(%s, -9, 9);\n" % [name, random_int(names.slice(0, -1))]])
	if roll < 0.5 and not names.is_empty(): return "%s = clampi(%s, -9, 9);\n" % [pick(names.filter(func(n): return n.begins_with("v"))) if names.any(func(n): return n.begins_with("v")) else "a", random_int(names)]
	if roll < 0.55: return "{ float d = %s; if (d < shared.best) { shared.best = d; shared.best_owner = self; } }\n".replace("{ float d", "if (true) { float d") % random_float(names)
	if roll < 0.6 and result == "": return "a += helper(%s, clampi(%s, -9, 9));\n" % [limit, random_int(names)]
	if roll < 0.72:
		return "if (%s) %s%s" % [random_condition(names), random_block(names, deep - 1, in_loop, result), "else " + random_block(names, deep - 1, in_loop, result) if dice.randf() < 0.5 else ""]
	# `i` names can be read, but only changed by the loop itself, so that every loop ends.
	name = "i" + name; var inner := names + [name]
	match dice.randi() % 6:
		0: return "for (int %s = 0; %s < %s; %s++) %s" % [name, name, limit, name, random_block(inner, deep - 1, true, result)]
		1: return "for (int %s : range(%s, %s)) %s" % [name, "clampi(%s, -2, 2)" % random_int(names, 1), limit, random_block(inner, deep - 1, true, result)]
		2: return "for (int %s : range(%s, %s, %s)) %s" % [name, limit, "clampi(%s, -3, 3)" % random_int(names, 1), pick(["-1", "-2", "2", "clampi(%s, 1, 2)" % random_int(names, 1), "0 - clampi(%s, 1, 2)" % random_int(names, 1)]), random_block(inner, deep - 1, true, result)]
		3: return "for (int %s : %s) %s" % [name, pick(["shared.counts", limit]), random_block(inner, deep - 1, true, result)]
		4: return "int %s = 0; while (%s < 4 && %s) { %s += 1; %s }\n" % [name, name, random_condition(names), name, random_block(inner, deep - 1, true, result).trim_prefix("{ ").strip_edges().trim_suffix("}")]
		_: return "for (int %s = 3; ; %s--) { if (%s < 0 || %s) { break; } %s }\n" % [name, name, name, random_condition(inner), random_block(inner, deep - 1, true, result).trim_prefix("{ ").strip_edges().trim_suffix("}")]

func random_script() -> String:
	next_name = 0
	var helper := random_block(["from", "to"], 2, false, " a"); var body := ""
	for i in 4: body += random_statement([], 3, false, "")
	return """extends Node3D;
CaseSharedLoop shared; int number = 0; int steps = 0; int a = 0; float x = 0.0;
int helper(int from, int to) { float delta = 0.5;
%sreturn clampi(from + to + a, -99, 99); }
void _process(float delta) {
%s}
""" % [helper.trim_prefix("{ ").strip_edges().trim_suffix("}"), body]

# How much a batch gains for loops, from the best case to the worst.
func loop_speed() -> void:
	var text := FileAccess.get_file_as_string("res://vm_tests/cases/object_loop.txt")
	var cases := {
		"8 turns for every object": "for (Vector2 p : shared.points) { float dx = p.x - position.x; float dy = p.y - position.z; x += dx * dx + dy * dy; }",
		"0 to 25 turns, uneven": "for (int i = 0; i < number * number; i++) { x = x * 0.5 + i * delta; }",
		"one object in 100 has 100 turns": "int turns = 1; if (steps == 1) { turns = 100; } for (int i = 0; i < turns; i++) { x = x * 0.5 + i * delta; }",
		"8 x 8 turns, with continue": "for (int i = 0; i < 8; i++) { for (int j = 0; j < 8; j++) { if (i == j) { continue; } x = x * 0.5 + i * j; } }",
		"8 turns that change a shared sum": "for (int i = 0; i < 8; i++) { shared.sum = shared.sum * 0.5 + i + x; }",
		"8 turns that count in an array": "for (int i = 0; i < 8; i++) { shared.counts[i] += number; }",
	}
	for title in cases:
		var path := "user://speed_%d_%d.cgd" % [OS.get_process_id(), loop_scripts]; loop_scripts += 1
		var file := FileAccess.open(path, FileAccess.WRITE); file.store_string(text.replace("LOOP", cases[title])); file.close()
		var script = load(path); var line := "%-34s 5000 objects:" % title; var normal := 0.0
		for batched in [false, true]:
			var holder := new_scene(batched)
			var shared = load("res://vm_tests/cases/shared_loop.cgd").new(); root.add_child(shared); shared.setup()
			for i in 5000:
				var o = script.new(); o.shared = shared; o.number = i % 6; o.steps = 1 if i % 100 == 0 else 0; holder.add_child(o)
			var times := []
			for step in 60 if batched else 25:
				var start := Time.get_ticks_usec()
				holder.step(0.016)
				times.append((Time.get_ticks_usec() - start) / 1000.0)
			var m := median(times); if not batched: normal = m
			line += "  %s %.2f ms" % ["batch" if batched else "normal", m]
			if batched: line += "  %.1f times  (%s%s)" % [normal / m, batches(holder)[0].report.get_slice("\n", 0), ", %d redone" % redone_steps(holder) if redone_steps(holder) else ""]
			holder.free(); shared.free()
		DirAccess.remove_absolute(path); print(line)
