#[compute]

#version 450

#VERSION_DEFINES

#extension GL_EXT_samplerless_texture_functions : require

// Corrects the light found by probe_gi_resolve.glsl, with the few pixels that were traced exactly (MODE_CORRECTION of
// probe_gi_short_rays.glsl), or as well as possible without hardware ray tracing (MODE_CORRECTION of probe_gi_resolve.glsl).
//
// Each texel of the correction has two averages for the same directions: the exact light, and what was found without rays. Their
// ratio changes much more slowly than the light, so it can be averaged over a larger area (MODE_FILTER, several times with increasing
// distances) and more time without losing detail. As it's relative, light that is switched off doesn't stay behind.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(constant_id = 0) const bool sc_half_res = false;

layout(set = 0, binding = 0, std140) uniform SceneData { // Same as in gi.glsl.
	mat4x4 inv_projection[2];
	mat4x4 cam_transform;
	vec4 eye_offset[2];

	ivec2 screen_size;
	float pad1;
	float pad2;
}
scene_data;

layout(set = 0, binding = 1) uniform texture2D exact_light; // A is how many frames were averaged.
layout(set = 0, binding = 2) uniform texture2D rough_light;
layout(set = 0, binding = 3) uniform utexture2D surface_buffer;

layout(push_constant, std430) uniform Params {
	uint view_index;
	int step_size;
	uint pad1;
	uint pad2;
}
params;

#include "probe_gi_surface_inc.glsl"

// The view space position of a pixel, from its linear depth.
vec3 view_position(vec2 store_pos, float depth) {
	vec2 ndc = (store_pos * (sc_half_res ? 2.0 : 1.0) + 0.5) / vec2(scene_data.screen_size) * 2.0 - 1.0;
	vec4 a = scene_data.inv_projection[params.view_index] * vec4(ndc, 1.0, 1.0);
	vec4 b = scene_data.inv_projection[params.view_index] * vec4(ndc, 0.5, 1.0);
	a.xyz /= a.w;
	b.xyz /= b.w;
	return mix(a.xyz, b.xyz, (-depth - a.z) / (b.z - a.z));
}

vec2 traced_pixel(ivec2 texel) {
	return vec2(texel * CORRECTION_BLOCK_SIZE + CORRECTION_BLOCK_SIZE / 2);
}

// How much a texel knows about a surface.
float surface_weight(ivec2 texel, vec3 position, vec3 normal, vec3 view_normal, float block_size) {
	uint surface = texelFetch(surface_buffer, texel, 0).r;
	if (surface == 0) {
		return 0.0;
	}
	float plane_distance = abs(dot(view_position(traced_pixel(texel), unpack_depth(surface)) - position, view_normal));
	return pow(max(dot(unpack_normal(surface), normal), 0.0), 8.0) * exp(-plane_distance / block_size);
}

#ifdef MODE_FILTER

layout(rgba16f, set = 0, binding = 4) uniform restrict writeonly image2D dest_exact_light;
layout(rgba16f, set = 0, binding = 5) uniform restrict writeonly image2D dest_rough_light;

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	ivec2 size = textureSize(exact_light, 0);
	if (any(greaterThanEqual(pos, size))) {
		return;
	}

	uint surface = texelFetch(surface_buffer, pos, 0).r;
	if (surface == 0) {
		imageStore(dest_exact_light, pos, vec4(0.0));
		imageStore(dest_rough_light, pos, vec4(0.0));
		return;
	}

	float depth = unpack_depth(surface);
	vec3 normal = unpack_normal(surface);
	vec3 view_normal = normal * mat3(scene_data.cam_transform); // Multiplies by the transpose.
	vec3 position = view_position(traced_pixel(pos), depth);
	float block_size = distance(view_position(traced_pixel(pos + ivec2(0, 1)), depth), position);

	vec4 exact = vec4(0.0);
	vec3 rough = vec3(0.0);
	float total = 0.0;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			ivec2 p = pos + ivec2(x, y) * params.step_size;
			if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size))) {
				continue;
			}
			float weight = (x == 0 ? 1.0 : 0.5) * (y == 0 ? 1.0 : 0.5) * surface_weight(p, position, normal, view_normal, block_size);
			// The ones that were averaged for longer are more precise.
			vec4 e = texelFetch(exact_light, p, 0);
			exact += vec4(e.rgb * e.a, e.a) * weight;
			rough += texelFetch(rough_light, p, 0).rgb * e.a * weight;
			total += weight;
		}
	}
	imageStore(dest_exact_light, pos, vec4(exact.rgb / max(exact.a, 1e-6), exact.a / max(total, 1e-6)));
	imageStore(dest_rough_light, pos, vec4(rough / max(exact.a, 1e-6), 1.0));
}

#endif // MODE_FILTER

#ifdef MODE_APPLY

layout(rgba16f, set = 0, binding = 4) uniform restrict image2D light_buffer;
layout(set = 0, binding = 5) uniform texture2D depth_buffer;
layout(set = 0, binding = 6) uniform texture2D normal_roughness_buffer;

#define MAX_CORRECTION 4.0

void main() {
	ivec2 store_pos = ivec2(gl_GlobalInvocationID.xy);
	vec4 light = imageLoad(light_buffer, store_pos);
	if (light.a <= 0.0) {
		return;
	}

	ivec2 pos = sc_half_res ? store_pos << 1 : store_pos;
	vec4 vertex = scene_data.inv_projection[params.view_index] * vec4((vec2(pos) + 0.5) / vec2(scene_data.screen_size) * 2.0 - 1.0, texelFetch(depth_buffer, pos, 0).r, 1.0);
	vertex.xyz /= vertex.w;
	vec3 view_normal = normalize(texelFetch(normal_roughness_buffer, pos, 0).xyz * 2.0 - 1.0);
	vec3 normal = mat3(scene_data.cam_transform) * view_normal;
	float block_size = distance(view_position(vec2(store_pos) + vec2(0.0, CORRECTION_BLOCK_SIZE), -vertex.z), vertex.xyz);

	vec2 texel = (vec2(store_pos) - float(CORRECTION_BLOCK_SIZE / 2)) / float(CORRECTION_BLOCK_SIZE);
	ivec2 base = ivec2(floor(texel));
	vec2 alpha = texel - vec2(base);
	ivec2 size = textureSize(exact_light, 0);
	vec3 exact = vec3(0.0);
	vec3 rough = vec3(0.0);
	float total = 0.0;
	for (int i = 0; i < 4; i++) {
		ivec2 offset = (ivec2(i) >> ivec2(0, 1)) & 1;
		ivec2 p = clamp(base + offset, ivec2(0), size - 1);
		vec2 w = mix(1.0 - alpha, alpha, vec2(offset));
		float weight = max(w.x * w.y, 0.01) * surface_weight(p, vertex.xyz, normal, view_normal, block_size);
		vec4 e = texelFetch(exact_light, p, 0);
		weight *= e.a;
		exact += e.rgb * weight;
		rough += texelFetch(rough_light, p, 0).rgb * weight;
		total += weight;
	}
	// Assume that the light was right until there is enough data.
	vec3 prior = rough / max(total, 1e-6) + 1e-6;
	light.rgb *= min((exact + prior) / (rough + prior), vec3(MAX_CORRECTION));
	imageStore(light_buffer, store_pos, light);
}

#endif // MODE_APPLY
