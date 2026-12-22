extends Node3D
# The same variables as ReviewController in the same places. Only a function
# that another one calls is different.
var settings: ReviewSettings
var speed := 1.0
const FACTOR := 1.0
func get_speed(number: int) -> float: return speed * settings.speed + _get_extra(number)
func _get_extra(number: int) -> float: return number * FACTOR * 3.0 + 0.5
