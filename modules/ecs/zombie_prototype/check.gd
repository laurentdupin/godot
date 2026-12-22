extends SceneTree
# Test run without a keyboard: compares both versions, measures them, and saves pictures.
#   godot --path . --script check.gd -- [compare] [measure] [shots] [bot]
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
	if "compare" in a: await compare()
	if "shots" in a: await shots()
	if "measure" in a: await measure()
	if "bot" in a: await bot()
	quit()

func use(packed: bool, state: PackedFloat32Array) -> void:
	game.packed = packed
	game._show_zombies(state)

# Same start, same fixed steps, no shooting: do zombies end up in the same places?
func compare() -> void:
	game.set_process(false); game.horde.set_process(false); game.packed_zombies.set_process(false)
	game.player.set_process(false); game.player.position = Vector3(3, 0, 5)
	var state: PackedFloat32Array = game._new_state(5000)
	game.horde.load_state(state); game.packed_zombies.load_native(state)
	for z in game.horde.get_children(): z.set_process(false)
	for s in 600:
		game.player.health = 0.0 # Nobody shoots.
		game.horde._process(0.016)
		for z in game.horde.get_children(): z._process(0.016)
		game.packed_zombies.step_native(0.016, 3, 5, 0, Horde.PUSH, Horde.SPAWN_DISTANCE)
		if s in [0, 59, 299, 599]:
			var x: PackedFloat32Array = game.horde.save_state(); var y: PackedFloat32Array = game.packed_zombies.save_native()
			var d := []
			for i in range(0, x.size(), 4): d.append(Vector2(x[i] - y[i], x[i + 1] - y[i + 1]).length())
			d.sort()
			print("step %d: position difference median %.5f m, 99%% below %.5f m, worst %.5f m" % [s + 1, d[2500], d[4950], d[4999]])
	game.horde.clear()
	game.horde.set_process(true); game.player.set_process(true); game.set_process(true); game.restart()

func measure() -> void:
	for n in [1000, 5000, 10000, 20000, 50000]:
		for packed in [false, true]:
			if n > 20000 and not packed: continue
			seed(7); game.count = n; game.packed = packed; game.restart(); game.player.speed = 9.0
			var ft := []; var st := []; var end := Time.get_ticks_msec() + 5000; var from := Time.get_ticks_msec() + 2000
			while Time.get_ticks_msec() < end:
				game.player.health = 100.0
				var ang := Time.get_ticks_msec() * 0.0007
				game.player.test_move = Vector2(cos(ang), sin(ang))
				var t := Time.get_ticks_usec(); await process_frame
				if Time.get_ticks_msec() > from: ft.append((Time.get_ticks_usec() - t) / 1000.0); st.append(game.packed_zombies.step_ms)
			ft.sort(); st.sort()
			print("%d zombies, %s: frame %.2f ms (%d fps), slowest 1%% %.2f ms%s" % [n, "packed " if packed else "scripts", ft[ft.size() / 2], int(1000.0 / ft[ft.size() / 2]), ft[int(ft.size() * 0.99)], ", zombie loop %.3f ms" % st[st.size() / 2] if packed else ""])

func shots() -> void:
	for packed in [false, true]:
		seed(7); game.count = 5000; game.packed = packed; game.restart()
		game.player.position = Vector3(0, 0, 0); game.player.speed = 9.0
		var end := Time.get_ticks_msec() + 9000
		while Time.get_ticks_msec() < end:
			game.player.health = 80.0
			var ang := Time.get_ticks_msec() * 0.0012
			game.player.test_move = Vector2(cos(ang), sin(ang)); await process_frame
		await RenderingServer.frame_post_draw
		var path: String = OS.get_environment("SHOTS") + ("/packed.png" if packed else "/scripts.png")
		print("saved ", path, " ", root.get_texture().get_image().save_png(path))
	var page: Image = game.get_node("HealthBars").get_image()
	if page: page.save_png(OS.get_environment("SHOTS") + "/bars.png")

# Two simple players: one runs straight to the exit, one steers around zombies.
func bot() -> void:
	game.packed = true; Engine.time_scale = 4.0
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
