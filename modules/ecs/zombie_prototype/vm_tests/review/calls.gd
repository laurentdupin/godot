extends Node3D
# The batch copies the functions of the controller into its own code.
var shared: ReviewShared
var number := 0
var steps := 0
func _process(delta: float) -> void:
	steps += 1
	position.x += shared.controller.get_speed(number) * delta
