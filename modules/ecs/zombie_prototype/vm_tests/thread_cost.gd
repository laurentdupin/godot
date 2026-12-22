extends SceneTree
# What it costs when nodes in other threads run next to a batch. Before they run, every
# object gets its values back, because they may read all of them.
#   godot --headless --fixed-fps 60 --path . --script vm_tests/thread_cost.gd [-- count=50000]
class Worker extends Node:
	var objects: Array[Node]
	var sum := 0.0
	func _process(_delta): for o in objects: sum += o.position.x
	func _physics_process(_delta): for o in objects: sum += o.position.x

func _initialize() -> void: run.call_deferred()

func median(all: Array) -> float: all.sort(); return all[all.size() / 2]

func run() -> void:
	var count := 50000
	for argument in OS.get_cmdline_user_args(): if argument.begins_with("count="): count = int(argument.get_slice("=", 1))
	print("%d objects, each with a node below it. Times in ms per frame, medians.\n%-34s %8s %8s | %8s %8s %8s %8s" % [count, "", "normal", "batch", "given", "giving", "taken", "taking"])
	# Each worker: its order, how many objects it reads, and whether it runs in the physics step.
	var cases := {
		"no other thread": [], "one worker that reads nothing": [[1, 0, false]], "one worker that reads 1 object": [[1, 1, false]], "one worker that reads all": [[1, count, false]],
		"two workers, orders 1 and 2": [[1, 0, false], [2, 0, false]], "two workers, orders -1 and 1": [[-1, 0, false], [1, 0, false]],
		"one worker in the physics step": [[1, 0, true]], "physics and normal, reading nothing": [[1, 0, true], [1, 0, false]],
	}
	var results := {}
	for batched in [false, true]:
		var top := Node3D.new(); var scene: Node3D = ECSScene.new() if batched else Node3D.new(); top.add_child(scene); root.add_child(top)
		var objects: Array[Node] = []
		for i in count:
			var o = load("res://vm_tests/review/alone.gd").new(); o.number = i % 7; o.add_child(Node3D.new()); scene.add_child(o); objects.append(o)
		for i in 5: await process_frame
		for title in cases:
			var workers := []
			for line in cases[title]:
				var worker := Worker.new(); worker.objects = objects.slice(0, line[1]); worker.set_process(not line[2]); worker.set_physics_process(line[2])
				worker.process_thread_group = Node.PROCESS_THREAD_GROUP_SUB_THREAD; worker.process_thread_group_order = line[0]; root.add_child(worker); workers.append(worker)
			for i in 5: await process_frame
			var frames := []; var parts := {"given_to_threads": [], "giving_to_threads": [], "used_outside": [], "objects": []}; var end := Time.get_ticks_msec() + 1500
			while Time.get_ticks_msec() < end:
				var from := Time.get_ticks_usec(); await process_frame; frames.append((Time.get_ticks_usec() - from) / 1000.0)
				if batched: var t: Dictionary = scene.get_status()[0].timings; for part in parts: parts[part].append(t[part])
			if not batched: results[title] = median(frames)
			else: print("%-34s %8.2f %8.2f | %8d %8.2f %8d %8.2f" % [title, results[title], median(frames), median(parts.given_to_threads), median(parts.giving_to_threads), median(parts.used_outside), median(parts.objects)])
			for worker in workers: worker.free()
		top.free()
	quit()
