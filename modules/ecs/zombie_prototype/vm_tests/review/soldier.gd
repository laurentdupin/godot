extends MeshInstance3D
var shared: ReviewShared
var number := 0
var steps := 0
func _process(delta: float) -> void:
	steps += 1
	position.y += delta * number * 0.01
	shared.sum = shared.sum * 0.5 + number
