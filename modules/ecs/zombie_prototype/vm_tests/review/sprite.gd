extends AnimatedSprite3D
# The engine changes its picture with internal processing, but only while it plays.
var number := 0
var steps := 0
func _process(delta: float) -> void:
	steps += 1
	position.x += delta
