extends SceneTree
# Test run without a keyboard: compares the versions, measures them, and saves pictures.
#   godot --path . --script check.gd -- [report] [exact] [compare] [measure] [shots] [bot]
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
	if "compare" in a: compare()
	if "shots" in a: await shots()
	if "measure" in a: await measure()
	if "bot" in a: await bot()
	quit()

func use(version: int, state: PackedFloat32Array) -> void:
	game.version = version
	game._show_zombies(state)

func report() -> void:
	use(BATCH, game._new_state(5000))
	print(game.batch.get_report())

# Runs zombie.cgd with the normal VM and with the batch VM, from the same start and
# with the shooting, the kills and the bites. Every value must be the same bit for bit.
func exact() -> void:
	for merge in [true, false]:
		game.batch.merge_smallest = merge
		for n in [1, 255, 256, 257, 3000]:
			var first := play(NORMAL, n)
			var second := play(BATCH, n)
			var at := -1
			for i in first.size():
				if first[i] != second[i]:
					at = i
					break
			print("%d zombies, merge %s: %s (%d kills, %d bites run by the normal VM)" % [n, merge, "IDENTICAL after 900 steps" if at < 0 else "DIFFERENT from step %d: %s / %s" % [at + 1, first[at].slice(0, 5), second[at].slice(0, 5)], second[-1][1], bites])
	game.batch.merge_smallest = true

var bites := 0

# One entry for each step: the player's health, kills, the closest zombie and all positions.
func play(version: int, n: int) -> Array:
	seed(11)
	game.set_process(false); game.player.set_process(false); game.horde.set_process(false)
	game.horde.kills = 0; bites = 0
	game.player.health = 100.0; game.player.position = Vector3(3, 0, 5)
	var state := PackedFloat32Array()
	for i in n: state.append_array([randf_range(-40, 40), randf_range(-40, 40), randf_range(2.5, 5.5), randf_range(5, 100)])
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
			bites += game.batch.get_timings().vm_calls
		else:
			for z in game.horde.get_children(): z._process(delta)
		var entry := [game.player.health, game.horde.kills, game.horde._new_distance, game.horde._new_closest.get_index(), hash(game.horde._new_count), hash(game.horde._new_sum)]
		if step % 30 == 29:
			game.batch.sync_to_nodes()
			entry.append(hash(game.horde.save_state()))
			var turns := PackedVector3Array()
			for z in game.horde.get_children(): turns.append(z.rotation)
			entry.append(hash(turns))
		result.append(entry)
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
			game.batch.sync_to_nodes()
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
			var end := Time.get_ticks_msec() + 5000; var from := Time.get_ticks_msec() + 2000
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
		var end := Time.get_ticks_msec() + 9000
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
