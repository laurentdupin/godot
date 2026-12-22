class_name ReviewControllerChanged
extends ReviewController
# The same names, but another place for each variable.
var before := 5
var getter_calls := 0
func _get(property):
	getter_calls += 1
	return null
