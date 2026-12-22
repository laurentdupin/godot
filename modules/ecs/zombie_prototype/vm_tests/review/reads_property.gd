extends Node3D
var target: Node3D
var plain: Node3D
var number := 0
var steps := 0
func _process(_delta: float) -> void:
	steps += 1
	position.y = plain.position.y + plain.global_position.x
	position.x += target.position.x
