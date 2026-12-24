#[compute]

#version 460

#VERSION_DEFINES

#extension GL_EXT_samplerless_texture_functions : require

#ifdef TRACE_HARDWARE
#extension GL_EXT_ray_query : require
#endif

// Applies the probes to the screen.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(constant_id = 0) const bool sc_half_res = false;

#define PROBE_GI_SAMPLE
#define PROBE_GI_SPECULAR
#define PROBE_GI_VISIBILITY
#ifdef TRACE_HARDWARE
#define PROBE_GI_VISIBILITY_EXACT
#endif
#include "probe_gi_inc.glsl"

#ifdef TRACE_HARDWARE
layout(set = 0, binding = 10) uniform accelerationStructureEXT scene;
#else
#include "probe_gi_voxel_inc.glsl"
#endif

layout(set = 0, binding = 9) uniform texture2D depth_buffer;
layout(set = 0, binding = 5) uniform texture2D normal_roughness_buffer;
layout(rgba16f, set = 0, binding = 6) uniform restrict writeonly image2D ambient_buffer;
layout(rgba16f, set = 0, binding = 7) uniform restrict writeonly image2D reflection_buffer;

layout(set = 0, binding = 8, std140) uniform SceneData { // Same as in gi.glsl.
	mat4x4 inv_projection[2];
	mat4x4 cam_transform;
	vec4 eye_offset[2];

	ivec2 screen_size;
	float pad1;
	float pad2;
}
scene_data;

layout(push_constant, std430) uniform Params {
	uint view_index;
	uint pad0;
	uint pad1;
	uint pad2;
}
params;

bool probe_gi_visible(uint cascade, vec3 position, vec3 normal, vec3 probe_position) {
#ifdef TRACE_HARDWARE
	// The position comes from the depth buffer, so it's less precise further away.
	vec3 to_camera = scene_data.cam_transform[3].xyz - position;
	float bias = length(to_camera) * 0.002 + probe_gi.cascades[cascade].spacing * 0.005;
	vec3 origin = position + (normal + normalize(to_camera)) * bias;
	vec3 rel = probe_position - origin;
	float dist = length(rel);
	if (dot(rel, normal) < -0.5 * dist) {
		return false; // Behind the surface.
	}
	rayQueryEXT query;
	rayQueryInitializeEXT(query, scene, gl_RayFlagsOpaqueEXT | gl_RayFlagsTerminateOnFirstHitEXT, 0xFF, origin, 0.0, rel / max(dist, 1e-5), dist);
	while (rayQueryProceedEXT(query)) {
	}
	return rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionNoneEXT;
#else
	return voxel_probe_visible(cascade, position, normal, probe_position);
#endif
}

void main() {
	ivec2 store_pos = ivec2(gl_GlobalInvocationID.xy);
	ivec2 pos = sc_half_res ? store_pos << 1 : store_pos;
	if (any(greaterThanEqual(pos, scene_data.screen_size))) {
		return;
	}

	vec4 ambient = vec4(0.0);
	vec4 reflection = vec4(0.0);

	float depth = texelFetch(depth_buffer, pos, 0).r;
	vec3 normal = texelFetch(normal_roughness_buffer, pos, 0).xyz * 2.0 - 1.0;
	if (depth > 0.0 && dot(normal, normal) > 0.0002) { // Encoded normals have any length, but are zero in the background.
		vec4 vertex = scene_data.inv_projection[params.view_index] * vec4((vec2(pos) + 0.5) / vec2(scene_data.screen_size) * 2.0 - 1.0, depth, 1.0);
		vertex.xyz /= vertex.w;

		mat3 to_world = mat3(scene_data.cam_transform);
		vec3 position = to_world * vertex.xyz; // Relative to the camera.
		normal = normalize(to_world * normalize(normal));
		vec3 view = normalize(to_world * (vertex.xyz - scene_data.eye_offset[params.view_index].xyz));

		// No traced reflections yet, the specular light is only right for rough surfaces.
		ambient = probe_gi_sample(0, position, true, normal, reflect(view, normal), true, reflection.rgb);
		reflection.a = ambient.a;

		// These buffers expect the color not to be multiplied by alpha.
		ambient.rgb *= probe_gi.energy / max(ambient.a, 1e-4);
		reflection.rgb *= probe_gi.energy / max(reflection.a, 1e-4);
	}

	imageStore(ambient_buffer, store_pos, ambient);
	imageStore(reflection_buffer, store_pos, reflection);
}
