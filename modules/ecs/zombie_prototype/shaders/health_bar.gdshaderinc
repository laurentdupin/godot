// Picks one bar from the HTML page and turns it towards the camera.
uniform sampler2D page : source_color, filter_linear, repeat_disable;
const vec2 GRID = vec2(8.0, 13.0);
varying flat float shown;

mat4 facing_camera(mat4 model, mat4 inv_view, mat4 view) {
	mat4 at = mat4(inv_view[0], inv_view[1], inv_view[2], vec4(model[3].xyz + vec3(0.0, 2.35, 0.0), 1.0));
	return view * at;
}

vec4 bar_color(vec2 uv) {
	float value = clamp(ceil(shown), 0.0, 100.0);
	vec2 cell = vec2(mod(value, GRID.x), floor(value / GRID.x));
	return texture(page, (cell + clamp(uv, 0.01, 0.99)) / GRID);
}
