class_name ReviewController
extends Node3D
var settings: ReviewSettings
var speed := 1.0
const FACTOR := 1.0
func get_speed(number: int) -> float: return speed * settings.speed + _get_extra(number)
func _get_extra(number: int) -> float: return number * FACTOR
