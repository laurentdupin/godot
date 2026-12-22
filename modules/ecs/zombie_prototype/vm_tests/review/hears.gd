extends Node3D
# Its own `_set()` and `_get()` must not hear what a batch does with its values.
var number := 0
var steps := 0
var heard := 0
func _set(_property, _value): heard += 1; return false
func _get(_property): heard += 1; return null
func _process(delta: float) -> void:
	steps += 1
	position.x += delta
	rotation.y += delta
