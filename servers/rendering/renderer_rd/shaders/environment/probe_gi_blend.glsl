#[compute]

#version 450

#VERSION_DEFINES

// Accumulates the traced rays in the octahedral maps of the probes, or moves the probes out of geometry.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

#include "probe_gi_inc.glsl"

layout(set = 0, binding = 2, std430) restrict readonly buffer Rays {
	vec4 data[];
}
rays;

#if defined(MODE_OFFSETS)
layout(rgba16f, set = 0, binding = 3) uniform restrict image2DArray offsets;
#elif defined(MODE_IRRADIANCE)
#define OCT_SIZE IRRADIANCE_OCT_SIZE
layout(rgba16f, set = 0, binding = 3) uniform restrict image2DArray atlas;
#elif defined(MODE_RADIANCE)
#define OCT_SIZE RADIANCE_OCT_SIZE
layout(rgba16f, set = 0, binding = 3) uniform restrict image2DArray atlas;
#else
#define OCT_SIZE DISTANCE_OCT_SIZE
layout(rg16f, set = 0, binding = 3) uniform restrict image2DArray atlas;
#endif

layout(push_constant, std430) uniform Params {
	vec4 rotation;

	uint cascade;
	uint ray_count;
	float max_frames;
	uint pad;
}
params;

#define RADIANCE_SHARPNESS 32.0

#ifdef MODE_OFFSETS

#define MAX_OFFSET 0.45 // In spacings, so probes can't swap places.
#define MIN_SURFACE_DISTANCE 0.2
#define SETTLE_FRAMES 24.0

void main() {
	ivec2 tile = ivec2(gl_GlobalInvocationID.xy);
	if (tile.x >= PROBE_AXIS * PROBE_AXIS || tile.y >= PROBE_AXIS) {
		return;
	}
	ivec3 local = probe_gi_tile_probe(tile, probe_gi.cascades[params.cascade].base);
	uint first_ray = uint(local.x + (local.y + local.z * PROBE_AXIS) * PROBE_AXIS) * params.ray_count;
	float spacing = probe_gi.cascades[params.cascade].spacing;

	ivec3 store_pos = ivec3(tile, int(params.cascade));
	vec4 state = probe_gi_is_new(params.cascade, local) ? vec4(0.0) : imageLoad(offsets, store_pos); // W is the age of the probe.

	uint back_faces = 0;
	float closest_back = 1e10;
	float closest_front = 1e10;
	float farthest_front = 0.0;
	vec3 closest_back_direction = vec3(0.0);
	vec3 closest_front_direction = vec3(0.0);
	vec3 farthest_front_direction = vec3(0.0);
	for (uint i = 0; i < params.ray_count; i++) {
		float dist = rays.data[first_ray + i].a / spacing;
		vec3 direction = probe_gi_ray_direction(i, params.ray_count, params.rotation);
		if (dist < 0.0) {
			back_faces++;
			if (-dist < closest_back) {
				closest_back = -dist;
				closest_back_direction = direction;
			}
		} else {
			if (dist < closest_front) {
				closest_front = dist;
				closest_front_direction = direction;
			}
			if (dist > farthest_front) {
				farthest_front = dist;
				farthest_front_direction = direction;
			}
		}
	}

	vec3 offset = state.xyz;
	if (back_faces * 4 > params.ray_count) {
		// Behind a surface, go to its other side.
		offset += closest_back_direction * (closest_back + MIN_SURFACE_DISTANCE * 0.5);
	} else if (state.w < SETTLE_FRAMES && closest_front < MIN_SURFACE_DISTANCE && dot(closest_front_direction, farthest_front_direction) <= 0.0) {
		// Too close to see much. Only done at first, as probes must stay still to converge.
		offset += farthest_front_direction * min(farthest_front, MIN_SURFACE_DISTANCE - closest_front);
	}
	if (length(offset) < MAX_OFFSET) {
		state.xyz = offset;
	}
	state.w = min(state.w + 1.0, 1000.0);
	imageStore(offsets, store_pos, state);
}

#else

// Every texel needs all of them, so split the work of finding them.
shared vec3 ray_directions[MAX_RAYS_PER_PROBE];

void main() {
	for (uint i = gl_LocalInvocationIndex; i < params.ray_count; i += gl_WorkGroupSize.x * gl_WorkGroupSize.y) {
		ray_directions[i] = probe_gi_ray_direction(i, params.ray_count, params.rotation);
	}
	memoryBarrierShared();
	barrier();

	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	const int tile_size = OCT_SIZE + 2;
	ivec2 tile = pos / tile_size;
	if (tile.x >= PROBE_AXIS * PROBE_AXIS || tile.y >= PROBE_AXIS) {
		return;
	}

	// Border texels repeat the texel at the other side of the octahedral fold, so bilinear filtering works.
	ivec2 texel = pos - tile * tile_size - 1;
	if (texel.x < 0 || texel.x >= OCT_SIZE) {
		texel = ivec2(clamp(texel.x, 0, OCT_SIZE - 1), OCT_SIZE - 1 - texel.y);
	}
	if (texel.y < 0 || texel.y >= OCT_SIZE) {
		texel = ivec2(OCT_SIZE - 1 - texel.x, clamp(texel.y, 0, OCT_SIZE - 1));
	}
	vec3 direction = probe_gi_oct_decode((vec2(texel) + 0.5) / float(OCT_SIZE));

	ivec3 local = probe_gi_tile_probe(tile, probe_gi.cascades[params.cascade].base);
	uint first_ray = uint(local.x + (local.y + local.z * PROBE_AXIS) * PROBE_AXIS) * params.ray_count;
	bool is_new = probe_gi_is_new(params.cascade, local);

	ivec3 store_pos = ivec3(pos, int(params.cascade));
	float max_distance = probe_gi.cascades[params.cascade].spacing * 1.75; // Just above the diagonal, further away doesn't matter.

	vec4 total = vec4(0.0);
	uint back_faces = 0;
	for (uint i = 0; i < params.ray_count; i++) {
		float cos_angle = max(dot(direction, ray_directions[i]), 0.0);
#ifndef MODE_IRRADIANCE
		if (cos_angle < 0.8) {
			continue; // Contributes less than a thousandth of the closest rays.
		}
#endif
		vec4 ray = rays.data[first_ray + i];
#ifdef MODE_IRRADIANCE
		if (ray.a < 0.0) {
			back_faces++;
			continue;
		}
		total += vec4(ray.rgb, 1.0) * cos_angle;
#elif defined(MODE_RADIANCE)
		if (ray.a < 0.0) {
			continue;
		}
		total += vec4(ray.rgb, 1.0) * pow(cos_angle, RADIANCE_SHARPNESS);
#else
		float dist = min(ray.a < 0.0 ? -ray.a * 0.2 : ray.a, max_distance);
		total += vec4(dist, dist * dist, 0.0, 1.0) * pow(cos_angle, 50.0);
#endif
	}

	vec4 prev = is_new ? vec4(0.0) : imageLoad(atlas, store_pos);

#ifdef MODE_IRRADIANCE
	if (back_faces * 4 > params.ray_count || total.a <= 0.0) {
		imageStore(atlas, store_pos, vec4(0.0)); // Inside of geometry.
		return;
	}
	// A plain average until there is enough history, so new probes converge quickly.
	float frames = min(prev.a + 1.0, params.max_frames);
	imageStore(atlas, store_pos, vec4(mix(prev.rgb, total.rgb / total.a, 1.0 / frames), frames));
#elif defined(MODE_RADIANCE)
	// Few rays go in a similar direction, so count how much each frame knows about it.
	if (prev.a <= 0.0) {
		// Start from the average light instead of black, but let it barely matter.
		vec4 average = vec4(0.0);
		for (uint i = 0; i < params.ray_count; i++) {
			vec4 ray = rays.data[first_ray + i];
			average += ray.a < 0.0 ? vec4(0.0) : vec4(ray.rgb, 1.0);
		}
		prev = vec4(average.rgb / max(average.a, 1.0), average.a > 0.0 ? 0.05 : 0.0);
	}
	float weight = min(prev.a + total.a, params.max_frames * float(params.ray_count) / (2.0 * (RADIANCE_SHARPNESS + 1.0)));
	if (total.a > 1e-6) {
		prev.rgb = mix(prev.rgb, total.rgb / total.a, min(total.a / weight, 1.0));
	}
	imageStore(atlas, store_pos, vec4(prev.rgb, weight));
#else
	if (total.a < 1e-6) {
		if (is_new) {
			imageStore(atlas, store_pos, vec4(max_distance, max_distance * max_distance, 0.0, 0.0));
		}
		return;
	}
	bool has_history = prev.x > 0.0;
	imageStore(atlas, store_pos, vec4(mix(prev.xy, total.xy / total.a, has_history ? 2.0 / params.max_frames : 1.0), 0.0, 0.0));
#endif
}

#endif // MODE_OFFSETS
