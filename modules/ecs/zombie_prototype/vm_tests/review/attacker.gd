extends Node3D
var shared: ReviewShared
var number := 0
var steps := 0
func _process(_delta: float) -> void:
	steps += 1
	if shared.protect:
		shared.blocked += 1
	else:
		shared.hits += 1
	shared.sum = shared.sum * 0.5 + number
