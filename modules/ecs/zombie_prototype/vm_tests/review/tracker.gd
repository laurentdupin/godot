extends Node3D
# Below an object. It has no turn, but wants to hear about every move.
var heard := 0
var places := Vector3.ZERO
func _notification(what: int) -> void:
	if what == NOTIFICATION_TRANSFORM_CHANGED or what == NOTIFICATION_LOCAL_TRANSFORM_CHANGED:
		heard += 1; places += global_position
