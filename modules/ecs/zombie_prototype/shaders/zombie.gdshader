shader_type spatial;
render_mode cull_back;
// COLOR.a says how much a vertex swings: arms and legs move as the zombie walks.

void vertex() {
	float swing = (COLOR.a - 0.5) * 2.0;
	vec3 at = MODEL_MATRIX[3].xyz;
	float phase = (at.x + at.z) * 2.5;
	VERTEX.z += sin(phase) * swing * 0.28;
	VERTEX.x += sin(phase * 0.5) * 0.05 * VERTEX.y;
}

void fragment() {
	ALBEDO = pow(COLOR.rgb, vec3(2.2)); // The colours are given as seen on screen.
	ROUGHNESS = 0.9;
}
