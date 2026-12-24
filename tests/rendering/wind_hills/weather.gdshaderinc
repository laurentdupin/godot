uniform sampler3D field : filter_linear, repeat_enable;
uniform vec3 to_sun;
uniform float seconds;
uniform float cover = 1.0;
const float BASE = 32.0;
const float TOP = 57.0;

float density(vec3 p) {
	float h = (p.y - BASE) / (TOP - BASE);
	p.xz -= vec2(1.7, 0.53) * (seconds + 9.0);
	vec3 uv = p * vec3(0.0039, 0.006, 0.0039);
	float shape = textureLod(field, uv, 0.0).r;
	float detail = textureLod(field, uv * 3.7, 0.0).r;
	float edge = 0.535 + 0.22 * h * h + 0.19 * (1.0 - smoothstep(0.0, 0.14, h));
	return clamp((shape + 0.34 * (detail - 0.5) - edge) * 10.5, 0.0, 1.0) * cover;
}

float sunlight(vec3 p) {
	vec3 step_ray = to_sun * ((TOP - BASE) / (8.0 * to_sun.y));
	p += to_sun * ((BASE - p.y) / to_sun.y) + step_ray * 0.5;
	float tau = 0.0;
	for (int i = 0; i < 8; i++) {
		tau += density(p);
		p += step_ray;
	}
	return 0.23 + 0.77 * exp(-0.49 * tau);
}
