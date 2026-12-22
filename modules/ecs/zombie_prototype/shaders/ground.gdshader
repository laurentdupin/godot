shader_type spatial;
varying vec3 at;

void vertex() {
	at = VERTEX;
}

void fragment() {
	vec2 near_line = abs(fract(at.xz / 10.0 - 0.5) - 0.5) * 10.0;
	float line = 1.0 - smoothstep(0.04, 0.12, min(near_line.x, near_line.y));
	float inside = step(max(abs(at.x), abs(at.z)), 120.0);
	ALBEDO = mix(vec3(0.05, 0.05, 0.06), mix(vec3(0.17, 0.2, 0.17), vec3(0.24, 0.28, 0.24), line), inside);
	ROUGHNESS = 1.0;
}
