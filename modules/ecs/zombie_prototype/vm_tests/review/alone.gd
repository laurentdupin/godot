extends Node3D
var number := 0
var steps := 0
var lifetime := 0.0
func _process(delta: float) -> void:
	steps += 1
	lifetime += delta
	position.x += (1.0 + number) * delta
	rotation.y += delta
