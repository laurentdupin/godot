#[compute]

#version 460

#VERSION_DEFINES

#extension GL_EXT_samplerless_texture_functions : require

#ifdef TRACE_HARDWARE
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#endif

// Traces rays from every probe of a cascade, and computes the light at the points they hit.
// Only trace_ray(), trace_shadow() and probe_gi_visible() depend on the tracing method.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

#define PROBE_GI_SAMPLE
#define PROBE_GI_VISIBILITY
#define PROBE_GI_VISIBILITY_RANDOM // Averages out in the probes.
#ifdef TRACE_HARDWARE
#define PROBE_GI_VISIBILITY_EXACT
#endif
#include "probe_gi_inc.glsl"
#include "probe_gi_voxel_inc.glsl"

layout(set = 0, binding = 8, std430) restrict writeonly buffer Rays {
	vec4 data[]; // Radiance and distance. The distance is negative if a back face was hit.
}
rays;

layout(push_constant, std430) uniform Params {
	vec4 rotation;

	uint cascade;
	uint ray_count;
	uint light_count;
	uint frame;

	vec4 sky_orientation; // Quaternion.

	vec3 sky_color;
	uint sky_mode;

	vec2 sky_border_size;
	float sky_energy;
	uint pad;
}
params;

#ifndef TRACE_HARDWARE
#define SHADOW_MAPS // Voxels are much thicker than what they contain.
#include "probe_gi_shadow_map_inc.glsl"
#endif
#include "probe_gi_light_inc.glsl"

void main() {
	uint ray = gl_GlobalInvocationID.x;
	uint probe = gl_GlobalInvocationID.y;
	if (ray >= params.ray_count || probe >= PROBE_AXIS * PROBE_AXIS * PROBE_AXIS) {
		return;
	}
	rng_state = (probe * params.ray_count + ray) * 1664525u + params.frame * 26699u + params.cascade * 7919u;
	rand();

	ivec3 probe_index = ivec3(probe % PROBE_AXIS, (probe / PROBE_AXIS) % PROBE_AXIS, probe / (PROBE_AXIS * PROBE_AXIS));
	vec3 offset = vec3(0.0);
	if (!probe_gi_is_new(params.cascade, probe_index)) {
		offset = texelFetch(sampler2DArray(probe_gi_offsets, probe_gi_sampler), ivec3(probe_gi_tile(probe_gi.cascades[params.cascade].base + probe_index), int(params.cascade)), 0).xyz;
	}
	vec3 origin = probe_gi.cascades[params.cascade].origin + (vec3(probe_index) + offset) * probe_gi.cascades[params.cascade].spacing;
	vec3 direction = probe_gi_ray_direction(ray, params.ray_count, params.rotation);

	Hit hit = trace_ray(origin, direction, FAR);
	vec3 radiance = hit_radiance(hit, direction);

	rays.data[probe * params.ray_count + ray] = vec4(min(radiance, vec3(10000.0)), hit.back_face ? -max(hit.dist, 1e-4) : hit.dist);
}
