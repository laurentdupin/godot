shader_type spatial;
render_mode unshaded, shadows_disabled, skip_vertex_transform;
#include "health_bar.gdshaderinc"
instance uniform float health = 100.0;

void vertex() {
	shown = health;
	VERTEX = (facing_camera(MODEL_MATRIX, INV_VIEW_MATRIX, VIEW_MATRIX) * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	ALBEDO = bar_color(UV).rgb;
}
