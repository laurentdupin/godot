extends SceneTree
# What an ordinary scene costs, in bytes and in time. To compare two engines, run it
# with both, several times in turn, while nothing else runs.
#   godot --headless --path . --script vm_tests/plain_speed.gd
class Walker extends Node3D:
	var speed := 1.0
	var steps := 0
	func _process(delta: float) -> void:
		steps += 1
		position.x += speed * delta

class Empty extends Node:
	func _process(_delta: float) -> void: pass

func _initialize() -> void: run.call_deferred()

func bytes(title: String, make: Callable) -> void:
	var nodes := []; nodes.resize(20000); var before := OS.get_static_memory_usage()
	for i in nodes.size(): nodes[i] = make.call()
	print("bytes %s %d" % [title, (OS.get_static_memory_usage() - before) / nodes.size()])
	for node in nodes: node.free()

# The fastest of many rounds, because other programs only make it slower.
func time(title: String, rounds: int, action: Callable) -> void:
	var best := 1 << 40
	for i in rounds:
		var start := Time.get_ticks_usec(); await action.call(); best = mini(best, Time.get_ticks_usec() - start)
	print("us %s %d" % [title, best])

func run() -> void:
	bytes("Node", func(): return Node.new())
	bytes("Node3D", func(): return Node3D.new())
	bytes("MeshInstance3D", func(): return MeshInstance3D.new())
	bytes("Control", func(): return Control.new())
	bytes("Node3D_with_script", func(): return Walker.new())
	var top := Node3D.new(); root.add_child(top)
	await time("empty_frame", 60, func(): await process_frame)
	for i in 20000: top.add_child(Empty.new())
	await time("process_20000_empty", 80, func(): await process_frame)
	top.free(); top = Node3D.new(); root.add_child(top)
	for i in 20000:
		var walker := Walker.new(); top.add_child(walker)
		if i % 4 == 0: walker.add_child(MeshInstance3D.new())
	await time("process_20000_walkers", 80, func(): await process_frame)
	await time("add_and_remove_100_of_20000", 60, func():
		for i in 100: top.add_child(Walker.new())
		await process_frame
		for i in 100: top.remove_child(top.get_child(-1)))
	await time("sort_after_a_change", 60, func(): top.get_child(500).process_priority ^= 1; await process_frame)
	await time("move_a_child", 60, func(): top.move_child(top.get_child(-1), 0); await process_frame)
	await time("move_and_read_20000", 40, func():
		for walker: Node3D in top.get_children(): walker.position.y += 1.0; walker.global_position)
	await time("disable_and_enable_20000", 20, func(): top.process_mode = Node.PROCESS_MODE_DISABLED; top.process_mode = Node.PROCESS_MODE_INHERIT)
	quit()
