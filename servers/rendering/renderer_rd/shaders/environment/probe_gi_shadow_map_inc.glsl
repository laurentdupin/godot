// The shadow maps that direct lighting uses. They are much more precise than the voxels, but only known in the view of the camera.

layout(set = 0, binding = 23) uniform texture2D shadow_atlas;
layout(set = 0, binding = 24, std140) uniform ShadowMaps {
	mat4 view_projection; // From world space.
	vec4 view_depth;
	vec4 splits[MAX_SHADOW_MAPS]; // Until what depth each one is used. 0 if there is none.
	mat4 matrices[MAX_SHADOW_MAPS * 4]; // From world space to the atlas.
}
shadow_maps;

float shadow_bias = 0.0; // How precise the lit positions are.

// Returns false if the shadows are not known there.
bool sample_shadow_map(int index, vec3 position, vec3 normal, vec3 direction, out bool lit) {
	vec4 world = vec4(position, 1.0);
	vec4 clip = shadow_maps.view_projection * world;
	float depth = dot(shadow_maps.view_depth, world);
	vec4 splits = shadow_maps.splits[index];
	// What only casts shadows outside of the view may not have been drawn.
	if (depth <= 0.0 || depth >= max(max(splits.x, splits.y), max(splits.z, splits.w)) || any(greaterThan(abs(clip.xy), vec2(clip.w)))) {
		return false;
	}
	int split = depth < splits.x ? 0 : (depth < splits.y ? 1 : (depth < splits.z ? 2 : 3));
	vec4 coord = shadow_maps.matrices[index * 4 + split] * vec4(position + (normal + direction * 0.5) * shadow_bias, 1.0);
	coord.xyz /= coord.w;
	lit = coord.z >= textureLod(sampler2D(shadow_atlas, probe_gi_sampler), coord.xy, 0.0).r;
	return true;
}
