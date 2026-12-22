extends SceneTree
# An ordinary scene that changes at random, also while it is being processed. Logs
# every call that Godot makes and prints a fingerprint. Two engines, or one engine
# with and without an ECSScene next to it, must print the same.
#   godot --headless --fixed-fps 60 --path . --script vm_tests/engine_trace.gd -- seed=1 [ecs]
class Item extends Node3D:
	var main: Object
	var number := 0
	var leave_when_disabled := false
	func _enter_tree(): main.note(number, 1)
	func _exit_tree(): main.note(number, 2)
	func _process(_delta): main.note(number, 3); main.act(self)
	func _physics_process(_delta): main.note(number, 4); main.act(self)
	func _notification(what):
		if what in [NOTIFICATION_PAUSED, NOTIFICATION_UNPAUSED, NOTIFICATION_DISABLED, NOTIFICATION_ENABLED, NOTIFICATION_CHILD_ORDER_CHANGED, NOTIFICATION_INTERNAL_PROCESS]: main.note(number, what)
		if what == NOTIFICATION_DISABLED and leave_when_disabled and get_parent(): get_parent().remove_child(self); main.away.append(self)

# Runs in its own thread group, so it only changes and counts what is its own.
class Counter extends Node:
	var count := 0
	func _process(_delta): count += 1

class Threaded extends Counter:
	func _process(_delta):
		count += 1
		for child in get_children():
			child.process_mode = (count + child.get_index()) % 5
			if count % 3 == 0: child.set_process(not child.is_processing())
			if count % 4 == 0: child.process_priority = (count + child.get_index()) % 3

var dice := RandomNumberGenerator.new()
var log := PackedInt32Array()
var top: Node3D
var away: Array[Node] = []
var next := 0
var leave_on_change: Item
var chance := 0.08

func note(number: int, what: int) -> void: log.append(number * 10000 + what)

func new_item() -> Item:
	var item := Item.new(); item.main = self; item.number = next; next += 1
	item.process_priority = dice.randi_range(-1, 1); item.process_physics_priority = dice.randi_range(-1, 1)
	item.leave_when_disabled = dice.randf() < 0.3
	return item

func pick(from: Item) -> Item:
	var node: Node = from
	for i in dice.randi_range(0, 4):
		var parent := node.get_parent()
		if parent == null or not node.is_inside_tree(): break
		node = parent.get_child(dice.randi() % parent.get_child_count())
		if node.get_child_count() and dice.randf() < 0.5: node = node.get_child(dice.randi() % node.get_child_count())
	return node if node is Item else null

func act(from: Item) -> void:
	if dice.randf() > chance: return
	var item := pick(from)
	if item == null or not item.is_inside_tree(): return
	var parent := item.get_parent(); var roll := dice.randi()
	match dice.randi() % 18:
		0, 1: var added := new_item(); item.add_child(added)
		2, 3: var added := new_item(); parent.add_child(added); if added.get_parent() == parent: parent.move_child(added, roll % parent.get_child_count())
		4: item.add_sibling(new_item())
		5: item.queue_free()
		6: parent.move_child(item, roll % parent.get_child_count())
		7: item.process_priority = roll % 3 - 1
		8: item.process_physics_priority = roll % 3 - 1
		9: item.set_process(not item.is_processing())
		10: item.set_physics_process(not item.is_physics_processing())
		11: item.process_mode = roll % 5
		12: item.reparent(top)
		13: parent.remove_child(item); away.append(item)
		14: paused = not paused
		15: item.process_thread_group = Node.PROCESS_THREAD_GROUP_MAIN_THREAD if roll % 2 else Node.PROCESS_THREAD_GROUP_INHERIT; item.process_thread_group_order = roll % 3 - 1
		16: item.set_process_internal(not item.is_processing_internal())
		17: leave_on_change = item; parent.move_child(item, 0)

# Synchronous, in the middle of the change.
func changed() -> void:
	if leave_on_change == null: return
	var item := leave_on_change; leave_on_change = null
	if is_instance_valid(item) and item.is_inside_tree() and item.number % 3 == 0: item.process_priority = item.process_priority

func _initialize() -> void:
	var ecs := false
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("seed="): dice.seed = int(argument.get_slice("=", 1))
		if argument == "ecs": ecs = true
	if ecs: root.add_child(ClassDB.instantiate("ECSScene"))
	tree_changed.connect(changed)
	run.call_deferred()

func run() -> void:
	top = Node3D.new(); root.add_child(top); top.process_mode = Node.PROCESS_MODE_ALWAYS
	for i in 60: var item := new_item(); top.add_child(item)
	var threaded := []
	for i in 4:
		var node := Threaded.new(); node.process_thread_group = Node.PROCESS_THREAD_GROUP_SUB_THREAD; node.process_mode = Node.PROCESS_MODE_ALWAYS; root.add_child(node); threaded.append(node)
		for n in 5: var child := Counter.new(); node.add_child(child); threaded.append(child)
	for frame in 600:
		log.append(-1); await process_frame
		if dice.randf() < 0.3: paused = false
		while away.size() > 3:
			var item = away.pop_front()
			if is_instance_valid(item) and not item.is_inside_tree() and item.get_parent() == null: (item as Item).process_mode = Node.PROCESS_MODE_INHERIT; top.add_child(item)
		# Also without any new node.
		if frame % 7 == 0 and top.get_child_count() > 3: top.move_child(top.get_child(-1), 1)
		var amount := top.find_children("*", "", true, false).size()
		chance = 0.02 if amount < 300 else 0.01
		if amount < 60: top.add_child(new_item())
		if amount > 500: top.get_child(dice.randi() % top.get_child_count()).queue_free()
	paused = false
	for node in threaded: log.append(node.count)
	print("TRACE %d entries, %d nodes made, %s" % [log.size(), next, log.to_byte_array().hex_encode().sha256_text()])
	# So that the first difference can be found.
	if OS.has_environment("TRACE"): FileAccess.open(OS.get_environment("TRACE"), FileAccess.WRITE).store_buffer(log.to_byte_array())
	for item in away: if is_instance_valid(item) and item.get_parent() == null: item.free()
	quit()
