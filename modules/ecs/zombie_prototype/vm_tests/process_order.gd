extends SceneTree
# Godot keeps the nodes that process in a sorted list and only puts new ones in
# place. Compares the order of the calls with the order that the tree asks for.
#   godot --headless --path . --script vm_tests/process_order.gd
class Item extends Node:
	var physics_calls: Array
	var calls: Array
	func _process(_delta): calls.append(self)
	func _physics_process(_delta): physics_calls.append(self)

var calls := []
var physics_calls := []

func expected(physics: bool) -> Array:
	var all := []; var open: Array[Node] = [root]
	while open:
		var node: Node = open.pop_back()
		if node is Item and (node.is_physics_processing() if physics else node.is_processing()): all.append(node)
		var children := node.get_children(); children.reverse(); open.append_array(children)
	var priorities := {}
	for node in all:
		var priority: int = node.process_physics_priority if physics else node.process_priority
		if not priorities.has(priority): priorities[priority] = []
		priorities[priority].append(node)
	var keys := priorities.keys(); keys.sort(); var result := []
	for key in keys: result.append_array(priorities[key])
	return result

func new_item() -> Item:
	var item := Item.new(); item.calls = calls; item.physics_calls = physics_calls; return item

func _initialize() -> void: run.call_deferred()

func run() -> void:
	var dice := RandomNumberGenerator.new(); dice.seed = 3; var wrong := 0; var checked := 0
	var top := Node.new(); root.add_child(top)
	for step in 1500:
		for i in dice.randi_range(1, 60 if step % 50 == 0 else 4):
			var all := top.find_children("*", "", true, false); var parent: Node = all[dice.randi() % all.size()] if all and dice.randf() < 0.5 else top
			var item := new_item(); parent.add_child(item); parent.move_child(item, dice.randi() % parent.get_child_count())
			if all.is_empty(): continue
			var other: Node = all[dice.randi() % all.size()]
			match dice.randi() % 8:
				0, 1: other.free()
				2: other.get_parent().move_child(other, dice.randi() % other.get_parent().get_child_count())
				3: other.process_priority = dice.randi_range(-1, 1)
				4: other.process_physics_priority = dice.randi_range(-1, 1)
				5: other.set_process(not other.is_processing())
				6: other.set_physics_process(not other.is_physics_processing())
				7: if not other.is_ancestor_of(parent) and other != parent: other.reparent(top)
		# A node that starts to process makes Godot sort again.
		var last := new_item(); top.add_child(last)
		var physics: bool = step % 2 == 0; var want := expected(physics)
		calls.clear(); physics_calls.clear()
		if physics: await physics_frame
		else: await process_frame
		calls.clear(); physics_calls.clear()
		if physics:
			while physics_calls.is_empty(): await process_frame
		else: await process_frame
		var got: Array = (physics_calls if physics else calls).slice(0, want.size())
		checked += 1
		if got != want: wrong += 1
	print("process order: %d wrong of %d steps, %d nodes at the end" % [wrong, checked, top.find_children("*", "", true, false).size()])
	quit(1 if wrong else 0)
