shader_type sky;
#include "weather.gdshaderinc"

void sky() {
	vec3 d = EYEDIR;
	float elevation = max(d.y, 0.0);
	vec3 sky_color = mix(vec3(0.72, 0.92, 1.0), vec3(0.015, 0.215, 0.63), 1.0 - exp(-5.3 * elevation));
	float sun = max(dot(d, to_sun), 0.0);
	sky_color += vec3(1.0, 0.78, 0.44) * pow(sun, 8.0) * 0.5;
	if (d.y > 0.018 && !AT_CUBEMAP_PASS && cover > 0.0) {
		float begin = (BASE - POSITION.y) / d.y;
		float ds = (TOP - BASE) / (40.0 * d.y);
		float jitter = fract(52.982 * fract(dot(SCREEN_UV * vec2(1920.0,1080.0), vec2(0.06711,0.00584))));
		vec3 p = POSITION + d * (begin + ds * jitter);
		vec3 light = vec3(0.0);
		float trans = 1.0;
		for (int i = 0; i < 40; i++) {
			float rho = density(p);
			if (rho > 0.001) {
				float absorption = 1.0 - exp(-rho * ds * 0.34);
				float shade = 0.0;
				for (int j = 1; j <= 4; j++) {
					shade += density(p + to_sun * float(j * j) * 0.95);
				}
				float h = clamp((p.y - BASE) / (TOP - BASE), 0.0, 1.0);
				vec3 cloud = mix(vec3(0.23,0.36,0.61), vec3(0.93,1.04,1.18), h);
				cloud += vec3(1.85,1.62,1.36) * exp(-1.25 * shade) * (1.0 + pow(sun, 10.0));
				light += cloud * absorption * trans;
				trans *= 1.0 - absorption;
				if (trans < 0.015) { break; }
			}
			p += d * ds;
		}
		sky_color = mix(sky_color, sky_color * trans + light, smoothstep(0.018, 0.14, d.y));
	}
	COLOR = sky_color;
}
