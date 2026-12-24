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

// The light that reaches each pixel, averaged over as many frames as possible. Nothing comes from the probes, so this is what they should
// look like: complete paths with exact materials and lights. Only used to check the accuracy of everything else.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(constant_id = 0) const bool sc_half_res = false;

#define PROBE_GI_SAMPLE
#define PROBE_GI_VISIBILITY
#define PROBE_GI_VISIBILITY_RANDOM
#define PROBE_GI_VISIBILITY_EXACT
#include "probe_gi_inc.glsl"
#include "probe_gi_voxel_inc.glsl"

layout(rgba32f, set = 0, binding = 8) uniform restrict image2D accumulated;
layout(set = 0, binding = 14) uniform texture2D normal_roughness_buffer;
layout(rgba16f, set = 0, binding = 15) uniform restrict writeonly image2D ambient_buffer;
layout(rgba16f, set = 0, binding = 16) uniform restrict writeonly image2D reflection_buffer;

layout(set = 0, binding = 17, std140) uniform SceneData { // Same as in gi.glsl.
	mat4x4 inv_projection[2];
	mat4x4 cam_transform;
	vec4 eye_offset[2];

	ivec2 screen_size;
	float pad1;
	float pad2;
}
scene_data;

layout(set = 0, binding = 18) uniform texture2D depth_buffer;

layout(push_constant, std430) uniform Params {
	uint view_index;
	uint cascade; // Where to start looking for data. Always 0.
	uint light_count;
	uint frame;

	vec4 sky_orientation; // Quaternion.

	vec3 sky_color;
	uint sky_mode;

	vec2 sky_border_size;
	float sky_energy;
	uint accumulated_frames;
}
params;

#define SAMPLES 4
#define MAX_BOUNCES 16

#define SKY_LOD 0.0
#define RAY_CONE 0.01
#include "probe_gi_light_inc.glsl"

vec3 random_diffuse_direction(vec3 normal) {
	float phi = 6.28318530718 * rand();
	float z = rand() * 2.0 - 1.0;
	return normalize(normal * 1.0001 + vec3(vec2(cos(phi), sin(phi)) * sqrt(1.0 - z * z), z));
}

// The light that arrives at a surface, divided by PI.
vec3 trace_path(vec3 position, vec3 normal, vec3 surface_normal) {
	vec3 light = vec3(0.0);
	vec3 throughput = vec3(1.0);
	for (int i = 0; i < MAX_BOUNCES; i++) {
		vec3 direction = random_diffuse_direction(normal);
		if (dot(direction, surface_normal) <= 0.0) {
			break; // Normal maps can point below the surface.
		}
		Hit hit = trace_ray(position + surface_normal * (0.001 + 0.00001 * length(position)), direction, FAR);
		if (!hit.hit) {
			light += throughput * sky_light(direction);
			break;
		}
		if (hit.back_face) {
			break;
		}
		vec3 albedo;
		vec3 emission;
		uint facing;
		if (!fetch_triangle_material(hit, albedo, emission)) {
			fetch_material(hit.position, hit.normal, albedo, emission, facing);
		}
		light += throughput * emission;
		throughput *= albedo;
		light += throughput * direct_light(hit.position, hit.normal);

		// End the paths that barely matter at random, and make up for it in the others.
		if (i > 2) {
			float survival = clamp(max(throughput.r, max(throughput.g, throughput.b)), 0.05, 1.0);
			if (rand() >= survival) {
				break;
			}
			throughput /= survival;
		}
		position = hit.position;
		normal = hit.normal;
		surface_normal = hit.normal;
	}
	return light;
}

void main() {
	ivec2 store_pos = ivec2(gl_GlobalInvocationID.xy);
	ivec2 pos = sc_half_res ? store_pos << 1 : store_pos;
	if (any(greaterThanEqual(pos, scene_data.screen_size))) {
		return;
	}

	vec4 result = vec4(0.0);
	float depth = texelFetch(depth_buffer, pos, 0).r;
	vec3 normal = texelFetch(normal_roughness_buffer, pos, 0).xyz * 2.0 - 1.0;
	if (depth > 0.0 && dot(normal, normal) > 0.0002) { // Encoded normals have any length, but are zero in the background.
		vec4 vertex = scene_data.inv_projection[params.view_index] * vec4((vec2(pos) + 0.5) / vec2(scene_data.screen_size) * 2.0 - 1.0, depth, 1.0);
		vertex.xyz /= vertex.w;
		float pixel_size = abs(scene_data.inv_projection[params.view_index][1][1] / vertex.w) * 2.0 / float(scene_data.screen_size.y);

		mat3 to_world = mat3(scene_data.cam_transform);
		vec3 position = to_world * vertex.xyz; // Relative to the camera.
		normal = normalize(to_world * normalize(normal));
		vec3 view = normalize(to_world * (vertex.xyz - scene_data.eye_offset[params.view_index].xyz));

		rng_state = uint(pos.x + pos.y * scene_data.screen_size.x) * 1664525u + params.view_index * 7919u + params.frame * 26699u;
		rand();

		// The depth is not precise, so find the surface again with a ray. It's missing there if it isn't part of the ray traced scene.
		vec3 surface = position + scene_data.cam_transform[3].xyz;
		vec3 surface_normal = normal;
		float margin = pixel_size * 4.0 / max(-dot(view, normal), 0.05) + 0.01;
		Hit primary = trace_ray(surface - view * margin, view, margin * 2.0);
		if (primary.hit) {
			surface = primary.position;
			surface_normal = primary.normal;
		} else {
			surface += (normal - view) * (0.001 + pixel_size * 0.75);
		}

		for (int i = 0; i < SAMPLES; i++) {
			result.rgb += min(trace_path(surface, normal, surface_normal), vec3(10000.0));
		}
		result = vec4(result.rgb / float(SAMPLES), 1.0);

		if (params.accumulated_frames > 0) {
			vec4 previous = imageLoad(accumulated, store_pos);
			result.rgb = mix(previous.rgb, result.rgb, 1.0 / float(params.accumulated_frames + 1));
		}
	}
	imageStore(accumulated, store_pos, result);

	result.rgb *= probe_gi.energy;
	imageStore(ambient_buffer, store_pos, result);
	imageStore(reflection_buffer, store_pos, result);
}
