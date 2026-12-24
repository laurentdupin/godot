shader_type spatial;
render_mode cull_disabled, specular_disabled;
#include "weather.gdshaderinc"

uniform bool grass;
uniform bool leaves;
varying vec3 world;

void vertex() {
	world = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	if (grass || leaves) {
		vec2 p = world.xz;
		float phase = dot(p, vec2(0.78,0.31)) - 2.8 * seconds + sin(p.y * 0.57 - seconds);
		float wave = smoothstep(-0.25, 1.0, sin(phase));
		float breeze = sin(dot(p, vec2(4.0, 2.0)) - seconds * 5.0);
		float flex = grass ? UV.y * UV.y : 0.23;
		vec2 bend = vec2(0.06 + 0.22 * wave + breeze * 0.034, 0.04 * sin(phase));
		if (grass) {
			vec2 away = p - CAMERA_POSITION_WORLD.xz;
			float distance_to_viewer = length(world - CAMERA_POSITION_WORLD);
			bend += 0.42 * away / max(length(away), 0.01) * (1.0 - smoothstep(0.35, 1.25, distance_to_viewer));
		}
		world.xz += bend * flex;
		world.y -= dot(bend, bend) * flex;
		VERTEX = (inverse(MODEL_MATRIX) * vec4(world,1.0)).xyz;
		if (grass) {
			COLOR.rgb *= INSTANCE_CUSTOM.rgb * mix(0.43, 1.34 + 0.48 * wave, UV.y);
		}
	}
}

void fragment() {
	ALBEDO = COLOR.rgb;
	if (!grass && !leaves) {
		float detail = textureLod(field, world * 0.077, 0.0).r;
		float flecks = textureLod(field, world * 0.53, 0.0).r;
		ALBEDO *= 0.65 + 0.42 * detail + 0.28 * flecks;
	}
	ROUGHNESS = 1.0;
}

void light() {
	float diffuse = max(dot(NORMAL, LIGHT), 0.0);
	if (grass || leaves) {
		diffuse = 0.28 + 0.72 * diffuse;
	}
	DIFFUSE_LIGHT += LIGHT_COLOR * ATTENUATION * diffuse * sunlight(world) / PI;
}
