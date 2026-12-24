// The surface of each pixel, to find it again in other frames.

vec2 surface_oct_wrap(vec2 v) {
	return (1.0 - abs(v.yx)) * vec2(v.x >= 0.0 ? 1.0 : -1.0, v.y >= 0.0 ? 1.0 : -1.0);
}

// Linear depth and world space normal, so they can be compared with other frames.
uint pack_surface(float depth, vec3 normal) {
	normal /= abs(normal.x) + abs(normal.y) + abs(normal.z);
	uvec2 n = uvec2(round(((normal.z >= 0.0 ? normal.xy : surface_oct_wrap(normal.xy)) * 0.5 + 0.5) * 255.0));
	return (packHalf2x16(vec2(min(depth, 65000.0), 0.0)) << 16) | (n.x << 8) | n.y;
}

float unpack_depth(uint surface) {
	return unpackHalf2x16(surface >> 16).x;
}

vec3 unpack_normal(uint surface) {
	vec2 f = vec2((surface >> 8) & 0xFF, surface & 0xFF) / 255.0 * 2.0 - 1.0;
	vec3 n = vec3(f, 1.0 - abs(f.x) - abs(f.y));
	if (n.z < 0.0) {
		n.xy = surface_oct_wrap(n.xy);
	}
	return normalize(n);
}
