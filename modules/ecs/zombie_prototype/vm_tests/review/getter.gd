class_name ReviewGetter
extends Node3D
# Hears of every read of a property that no script variable answers.
var calls := 0
func _get(property):
	if property == &"position": calls += 1
	return null
