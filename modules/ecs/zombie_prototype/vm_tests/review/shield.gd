extends Node3D
var shared: ReviewShared
var number := 0
var steps := 0
func _process(_delta: float) -> void:
	steps += 1
	shared.protect = not shared.protect
