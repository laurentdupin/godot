shader_type spatial;
render_mode unshaded, shadows_disabled, skip_vertex_transform;
#include "health_bar.gdshaderinc"


void vertex() {
	shown = INSTANCE_CUSTOM.x;
	VERTEX = (facing_camera(MODEL_MATRIX, INV_VIEW_MATRIX, VIEW_MATRIX) * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	ALBEDO = bar_color(UV).rgb;
}
