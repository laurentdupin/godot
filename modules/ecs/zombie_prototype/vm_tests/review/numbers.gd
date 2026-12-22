extends Node3D
# A step of 0, and calculations that must not matter in a branch that is not taken.
var number := 0
var step := 0 # -1, 0 or 1
var distance := 0.0
var steps := 0
var total := 0
var index := -1
func _process(_delta: float) -> void:
	steps += 1
	for i in range(0, 5, step):
		total += i + 1
	for i in range(5, 0, step):
		total += i * 10
	for i in range(3, 3, step):
		total += 1000
	if distance > 0.0:
		index = int(100.0 / distance)
	position.x = index
