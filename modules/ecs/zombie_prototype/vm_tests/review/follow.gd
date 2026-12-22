extends Node3D
var shared: ReviewShared
var number := 0
var steps := 0
func _process(delta: float) -> void:
	steps += 1
	position.x += shared.controller.settings.speed * delta
