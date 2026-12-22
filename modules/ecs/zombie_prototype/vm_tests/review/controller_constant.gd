extends Node3D
# As ReviewController, with another constant.
var settings: ReviewSettings
var speed := 1.0
const FACTOR := 5.0
func get_speed(number: int) -> float: return speed * settings.speed + _get_extra(number)
func _get_extra(number: int) -> float: return number * FACTOR
