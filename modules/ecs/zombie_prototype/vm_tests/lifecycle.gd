extends SceneTree
# Scripts that take a node out of the tree while the engine is changing it. This
# crashed the engine, also without an ECSScene.
#   godot --headless --path . --script vm_tests/lifecycle.gd
class Leaves extends Node:
	var on := 0
	func _notification(what): if what == on and get_parent(): get_parent().remove_child(self)
	func _process(_delta): pass

var leaving: Node

func _initialize() -> void: run.call_deferred()

func run() -> void:
	var made := 0
	for on in [Node.NOTIFICATION_DISABLED, Node.NOTIFICATION_PAUSED, Node.NOTIFICATION_ENABLED, Node.NOTIFICATION_UNPAUSED]:
		var node := Leaves.new(); root.add_child(node)
		if on in [Node.NOTIFICATION_ENABLED, Node.NOTIFICATION_UNPAUSED]: node.process_mode = Node.PROCESS_MODE_DISABLED
		node.on = on
		node.process_mode = Node.PROCESS_MODE_INHERIT if node.process_mode == Node.PROCESS_MODE_DISABLED else Node.PROCESS_MODE_DISABLED
		if not node.is_inside_tree(): made += 1
		node.free()
	# The parent leaves while two of its children change places.
	var parent := Node.new(); root.add_child(parent)
	for i in 3: parent.add_child(Leaves.new())
	leaving = parent
	tree_changed.connect(func():
		if leaving: var node := leaving; leaving = null; root.remove_child(node))
	parent.move_child(parent.get_child(2), 0)
	if not parent.is_inside_tree(): made += 1
	parent.free()
	await process_frame
	print("lifecycle: %d of 5 nodes left during a change" % made)
	quit(0 if made == 5 else 1)
