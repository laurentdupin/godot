#[compute]

#version 450

#VERSION_DEFINES

#extension GL_EXT_samplerless_texture_functions : require

// Removes the noise of the light found by probe_gi_short_rays.glsl, by averaging it over time (MODE_TEMPORAL) and then
// with similar pixels nearby (MODE_SPATIAL, several times with increasing distances).
// Based on "Spatiotemporal Variance-Guided Filtering" (Schied et al. 2017).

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

layout(set = 0, binding = 1) uniform texture2D source; // RGB is light. In history, A is how many frames were averaged.

layout(push_constant, std430) uniform Params {
	mat4 reprojection; // From view space to the previous clip space.

	vec4 previous_depth; // From view space to the previous linear depth.

	uint view_index;
	int step_size;
	bool history_valid;
	bool last_pass;

	float max_frames;
	uint frame;
	uint pad1;
	uint pad2;
}
params;

float luminance(vec3 color) {
	return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

#include "probe_gi_surface_inc.glsl"

// Many GPUs round down when storing 16 bit floats, which makes the light darker each time it's averaged with the next frame.
// Round randomly to one of the closest values instead, so it's right on average.
vec3 round_to_half(vec3 color, ivec2 pos) {
	uint state = (uint(pos.x) * 1973u + uint(pos.y) * 9277u + params.frame * 26699u + uint(params.step_size) * 3571u) * 747796405u + 2891336453u;
	state = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
	float random = float(((state >> 22u) ^ state) & 0xFFFFu) / 65536.0;
	vec3 ulp = exp2(floor(log2(max(color, vec3(6.2e-5)))) - 10.0);
	return floor(color / ulp + random) * ulp;
}

#ifdef MODE_TEMPORAL

layout(set = 0, binding = 2) uniform texture2D depth_buffer;
layout(set = 0, binding = 3) uniform texture2D normal_roughness_buffer;
layout(set = 0, binding = 4) uniform texture2D history;
layout(set = 0, binding = 5) uniform texture2D history_moments; // Average luminance, and average squared luminance.
layout(set = 0, binding = 6) uniform utexture2D history_surface;
layout(rgba16f, set = 0, binding = 7) uniform restrict writeonly image2D dest;
layout(rg16f, set = 0, binding = 8) uniform restrict writeonly image2D dest_moments;
layout(r32ui, set = 0, binding = 9) uniform restrict writeonly uimage2D dest_surface;

void main() {
	ivec2 store_pos = ivec2(gl_GlobalInvocationID.xy);
	ivec2 pos = sc_half_res ? store_pos << 1 : store_pos;
	if (any(greaterThanEqual(pos, scene_data.screen_size))) {
		return;
	}

	vec4 color = texelFetch(source, store_pos, 0);
	if (color.a == 0.0) {
		imageStore(dest, store_pos, vec4(0.0));
		imageStore(dest_moments, store_pos, vec4(0.0));
		imageStore(dest_surface, store_pos, uvec4(0));
		return;
	}

	float l = luminance(color.rgb);
	vec2 moments = vec2(l, l * l);

	vec4 vertex = scene_data.inv_projection[params.view_index] * vec4((vec2(pos) + 0.5) / vec2(scene_data.screen_size) * 2.0 - 1.0, texelFetch(depth_buffer, pos, 0).r, 1.0);
	vertex.xyz /= vertex.w;
	vertex.w = 1.0;
	vec3 view_normal = normalize(texelFetch(normal_roughness_buffer, pos, 0).xyz * 2.0 - 1.0);
	vec3 normal = normalize(mat3(scene_data.cam_transform) * view_normal);

	float frames = 0.0;
	if (params.history_valid) {
		vec4 previous = params.reprojection * vertex;
		float depth = dot(params.previous_depth, vertex);
		// The pixels of the half resolution buffers are where they were sampled, not at the center of the area they cover.
		vec2 pixel = (previous.xy / previous.w * 0.5 + 0.5) * vec2(scene_data.screen_size) - 0.5;
		if (sc_half_res) {
			pixel *= 0.5;
		}
		ivec2 size = textureSize(history, 0);
		ivec2 base = ivec2(floor(pixel));
		vec2 alpha = pixel - vec2(base);
		// Neighbor pixels of a surface seen from the side have very different depths.
		float tolerance = depth * 0.01 / max(abs(dot(view_normal, normalize(vertex.xyz))), 0.1);

		vec4 previous_color = vec4(0.0);
		vec2 previous_moments = vec2(0.0);
		float total = 0.0;
		for (int i = 0; i < 4 && previous.w > 0.0; i++) {
			ivec2 offset = (ivec2(i) >> ivec2(0, 1)) & 1;
			ivec2 p = base + offset;
			if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size))) {
				continue;
			}
			uint surface = texelFetch(history_surface, p, 0).r;
			if (surface == 0 || abs(unpack_depth(surface) - depth) > tolerance || dot(unpack_normal(surface), normal) < 0.8) {
				continue; // Another surface was here.
			}
			vec2 w = mix(1.0 - alpha, alpha, vec2(offset));
			float weight = w.x * w.y;
			previous_color += texelFetch(history, p, 0) * weight;
			previous_moments += texelFetch(history_moments, p, 0).rg * weight;
			total += weight;
		}
		if (total > 0.01) {
			previous_color /= total;
			previous_moments /= total;
			frames = min(previous_color.a, params.max_frames - 1.0);
			float blend = 1.0 / (frames + 1.0);
			color.rgb = mix(previous_color.rgb, color.rgb, blend);
			moments = mix(previous_moments, moments, blend);
		}
	}

	imageStore(dest, store_pos, vec4(round_to_half(color.rgb, store_pos), frames + 1.0));
	imageStore(dest_moments, store_pos, vec4(moments, 0.0, 0.0));
	imageStore(dest_surface, store_pos, uvec4(pack_surface(dot(vec4(0.0, 0.0, -1.0, 0.0), vertex), normal)));
}

#endif // MODE_TEMPORAL

#ifdef MODE_SPATIAL

layout(set = 0, binding = 2) uniform texture2D moments_buffer;
layout(set = 0, binding = 3) uniform utexture2D surface_buffer;
layout(rgba16f, set = 0, binding = 4) uniform restrict writeonly image2D dest;
layout(rgba16f, set = 0, binding = 5) uniform restrict image2D reflection_buffer;

vec3 view_position(ivec2 store_pos, float depth) {
	ivec2 pos = sc_half_res ? store_pos << 1 : store_pos;
	vec4 a = scene_data.inv_projection[params.view_index] * vec4((vec2(pos) + 0.5) / vec2(scene_data.screen_size) * 2.0 - 1.0, 1.0, 1.0);
	vec4 b = scene_data.inv_projection[params.view_index] * vec4((vec2(pos) + 0.5) / vec2(scene_data.screen_size) * 2.0 - 1.0, 0.5, 1.0);
	a.xyz /= a.w;
	b.xyz /= b.w;
	return mix(a.xyz, b.xyz, (-depth - a.z) / (b.z - a.z));
}

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	ivec2 size = textureSize(source, 0);
	if (any(greaterThanEqual(pos, size))) {
		return;
	}

	vec4 center = texelFetch(source, pos, 0);
	uint surface = texelFetch(surface_buffer, pos, 0).r;
	if (surface == 0) {
		imageStore(dest, pos, vec4(0.0));
		return;
	}

	float depth = unpack_depth(surface);
	vec3 normal = unpack_normal(surface);
	vec3 view_normal = normal * mat3(scene_data.cam_transform); // Multiplies by the transpose.
	vec3 position = view_position(pos, depth);
	// The view ray of a pixel is linear in screen space.
	vec3 position_x = view_position(pos + ivec2(1, 0), depth) - position;
	vec3 position_y = view_position(pos + ivec2(0, 1), depth) - position;
	// Details that are larger than a pixel must not be mixed, no matter how far they are.
	float plane_scale = 1.0 / (length(position_y) * (sc_half_res ? 0.5 : 1.0) + depth * 0.0005);

	// How much the light should vary because of the noise. Look at the neighbors too, or bright outliers would be kept.
	vec2 moments = vec2(0.0);
	float frames = 0.0;
	float moments_weight = 0.0;
	int radius = center.a < 4.0 ? 2 : 1;
	for (int y = -radius; y <= radius; y++) {
		for (int x = -radius; x <= radius; x++) {
			ivec2 p = pos + ivec2(x, y);
			if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size))) {
				continue;
			}
			uint s = texelFetch(surface_buffer, p, 0).r;
			if (s == 0 || abs(unpack_depth(s) - depth) > depth * 0.05) {
				continue;
			}
			moments += texelFetch(moments_buffer, p, 0).rg;
			moments_weight += 1.0;
		}
	}
	moments /= max(moments_weight, 1.0);
	float variance = max(moments.y - moments.x * moments.x, 0.0) / max(center.a, 1.0);
	float l = luminance(center.rgb);
	float luminance_scale = 1.0 / (4.0 * sqrt(variance) / float(params.step_size) + 0.02 * moments.x + 1e-5);

	vec3 color = center.rgb;
	float total = 1.0;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			ivec2 offset = ivec2(x, y) * params.step_size;
			ivec2 p = pos + offset;
			if (offset == ivec2(0) || any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size))) {
				continue;
			}
			uint s = texelFetch(surface_buffer, p, 0).r;
			if (s == 0) {
				continue;
			}
			vec3 c = texelFetch(source, p, 0).rgb;
			vec3 rel = (position + position_x * float(offset.x) + position_y * float(offset.y)) * (unpack_depth(s) / depth) - position;
			float weight = (x == 0 ? 1.0 : 0.5) * (y == 0 ? 1.0 : 0.5);
			weight *= pow(max(dot(unpack_normal(s), normal), 0.0), 32.0);
			weight *= exp(-abs(dot(rel, view_normal)) * plane_scale - abs(luminance(c) - l) * luminance_scale);
			color += c * weight;
			total += weight;
		}
	}
	color /= total;

	if (params.last_pass) {
		vec4 reflection = imageLoad(reflection_buffer, pos);
		imageStore(reflection_buffer, pos, vec4(reflection.rgb * luminance(color), reflection.a));
		imageStore(dest, pos, vec4(round_to_half(color, pos), reflection.a));
	} else {
		imageStore(dest, pos, vec4(round_to_half(color, pos), center.a));
	}
}

#endif // MODE_SPATIAL
