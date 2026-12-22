extends SceneTree
# Thread groups next to an ECSScene. Godot runs a sub-thread group while the main
# thread waits, and its nodes may read everything. So a batch must have given all
# values back by then, and an object that moves to another group leaves its batch.
#   godot --headless --fixed-fps 60 --path . --script vm_tests/thread_groups.gd [-- only=reads]
class Worker extends Node:
	var objects: Array[Node]
	var log := PackedFloat64Array()
	func _process(_delta):
		var sum := 0.0
		for o in objects:
			if is_instance_valid(o) and o.is_inside_tree(): sum = sum * 0.5 + o.position.x + o.global_position.y + o.steps
		log.append(sum)
	func _physics_process(delta): _process(delta)

# Changes its own children all the time, in its own thread.
class Busy extends Node:
	var changes := 0
	func _process(_delta):
		for i in 20:
			for child in get_children():
				child.process_mode = Node.PROCESS_MODE_DISABLED if child.process_mode == Node.PROCESS_MODE_INHERIT else Node.PROCESS_MODE_INHERIT
				child.set_process(not child.is_processing()); child.process_priority = i % 3
				changes += 1

class Child extends Node:
	func _process(_delta): pass

var failed := 0

func _initialize() -> void: run.call_deferred()

func run() -> void:
	for i in 3: await process_frame # The first frames are not like the others.
	for what in ["reads", "reads in physics", "busy threads", "an object gets a thread", "an object gets a thread in a frame", "all objects get a thread", "the scene gets a thread", "the parent gets a thread", "a child gets a thread", "main thread group"]:
		if Array(OS.get_cmdline_user_args()).any(func(a): return a.begins_with("only=") and not a.get_slice("=", 1) in what): continue
		var a := await play(false, what); var b := await play(true, what)
		var same: bool = var_to_bytes(a.log) == var_to_bytes(b.log); var note := ""
		if not a.log or not b.log: same = false
		# Each of these also has to use batches, or the comparison says nothing.
		if b.before != 40: note += ", not in a batch at first"
		if b.after != (40 if what in ["reads", "reads in physics", "busy threads"] else (0 if what in ["all objects get a thread", "the scene gets a thread", "the parent gets a thread"] else 39)) and not "in a frame" in what: note += ", wrong number in batches"
		if b.again != 40: note += ", not back in a batch"
		if what == "busy threads" and b.looks > 2: note += ", threads made the scene look %d times" % b.looks
		if note: same = false
		if not same: failed += 1
		print("%s  %s  (in batches: %d, %d, %d; looked %d times%s)" % ["same " if same else "WRONG", what, b.before, b.after, b.again, b.looks, note])
		if not same:
			for i in mini(a.log.size(), b.log.size()):
				if var_to_bytes(a.log[i]) != var_to_bytes(b.log[i]): print("   first difference, entry %d\n   normal %s\n   batch  %s" % [i, str(a.log[i]).left(300), str(b.log[i]).left(300)]); break
	var wrong := await matrices()
	if wrong: failed += 1
	print("%s  matrices that several threads ask for at once, in an ordinary scene: %d wrong" % ["WRONG" if wrong else "same ", wrong])
	print("thread groups: %d failed" % failed)
	quit(1 if failed else 0)

class Turns extends Node3D:
	func _process(delta): position.x += delta; rotation.y += delta

# Godot makes a matrix when it is first needed. Two threads could rotate it twice.
func matrices() -> int:
	var top := Node3D.new(); root.add_child(top); var objects: Array[Node] = []; var workers := []; var wrong := 0
	for i in 40: var o := Turns.new(); top.add_child(o); objects.append(o)
	for i in 6:
		var worker := Reader.new(); worker.objects = objects; worker.process_thread_group = Node.PROCESS_THREAD_GROUP_SUB_THREAD
		worker.process_thread_group_order = 1; root.add_child(worker); workers.append(worker)
	for frame in 200:
		await process_frame
		for o in objects: if not o.basis.is_equal_approx(Basis.from_euler(o.rotation)): wrong += 1
	for node in workers + [top]: node.free()
	return wrong

class Reader extends Node:
	var objects: Array[Node]
	var sum := 0.0
	func _process(_delta): for o in objects: sum += o.global_position.y

func count(scene: Node) -> int:
	if not scene is ECSScene: return 0
	return scene.get_status().filter(func(e): return e.batch).reduce(func(sum, e): return sum + e.count, 0)

func looks(scene: Node) -> int: return scene.get_look_count() if scene.has_method("get_look_count") else 0

func play(batched: bool, what: String) -> Dictionary:
	var top := Node3D.new(); top.position.y = 3.0
	var scene: Node3D = ECSScene.new() if batched else Node3D.new()
	if batched: scene.minimum_batch_size = 4
	var level := Node3D.new(); scene.add_child(level); top.add_child(scene); root.add_child(top)
	var objects: Array[Node] = []
	for i in 40:
		var o = load("res://vm_tests/review/squad.gd").new(); o.number = i; objects.append(o)
		var child := MeshInstance3D.new(); child.position.x = i; o.add_child(child); level.add_child(o)
	var others: Array[Node] = []
	if what.begins_with("reads"):
		for i in 6:
			var worker := Worker.new(); worker.objects = objects; others.append(worker)
			worker.set_process(what == "reads"); worker.set_physics_process(what != "reads")
	if what == "busy threads":
		for i in 8:
			var busy := Busy.new(); others.append(busy)
			for n in 5: busy.add_child(Child.new())
	for node in others: node.process_thread_group = Node.PROCESS_THREAD_GROUP_SUB_THREAD; root.add_child(node)
	var changing: Array[Node] = []; var group := Node.PROCESS_THREAD_GROUP_SUB_THREAD
	match what:
		"an object gets a thread", "an object gets a thread in a frame": changing = [objects[7]]
		"all objects get a thread": changing = objects
		"the scene gets a thread": changing = [scene]
		"the parent gets a thread": changing = [level]
		"a child gets a thread": changing = [objects[7].get_child(0)]
		"main thread group": changing = [objects[7]]; group = Node.PROCESS_THREAD_GROUP_MAIN_THREAD
	var log := []; var result := {"log": log, "looks": 0}
	await process_frame
	for step in 40:
		if step == 10: result.before = count(scene); result.looks = -looks(scene)
		if step == 25: result.after = count(scene); result.looks += looks(scene)
		if step in [10, 25]:
			for node in changing:
				var change := func(): node.process_thread_group = group if step == 10 else Node.PROCESS_THREAD_GROUP_INHERIT
				if "in a frame" in what: change.call_deferred() # Between two groups of the same frame.
				else: change.call()
		await process_frame
		# Not every frame, so that the values also stay in the batch for a while.
		if step % 5 == 4 or step in [10, 11, 25, 26]:
			var entry := []
			for o in objects: entry.append([o.steps, o.position, o.rotation, o.get_child(0).global_position])
			log.append(entry)
	result.again = count(scene)
	for node in others:
		if node is Worker and what == "reads": log.append(node.log)
		if node is Worker and what != "reads": log.append(node.log.size() > 5)
		if node is Busy: log.append(node.changes)
	for node in others: node.free()
	top.free()
	return result
