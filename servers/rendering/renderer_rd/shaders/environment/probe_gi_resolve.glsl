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

// Applies the probes to the screen.
//
// The probes are too far apart to know what is between them, like a street that is narrower than their distance. That matters
// most far away, where they can be further apart than whole buildings. So each pixel follows a random direction through the
// depth buffer first. If something is there, the light is what the previous frame shows at that point. Otherwise it's what
// arrives at the probes from that direction. The result is noisy, see probe_gi_denoise.glsl.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(constant_id = 0) const bool sc_half_res = false;

#define PROBE_GI_SAMPLE
#define PROBE_GI_SPECULAR
#define PROBE_GI_VISIBILITY
#define PROBE_GI_VISIBILITY_RANDOM
#define PROBE_GI_RADIANCE
#ifdef TRACE_HARDWARE
#define PROBE_GI_VISIBILITY_EXACT
#endif
#include "probe_gi_inc.glsl"
#include "probe_gi_voxel_inc.glsl"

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
	float pad;

	// Rows of a matrix from world space to the screen of the previous frame.
	vec4 previous_x;
	vec4 previous_y;
	vec4 previous_depth; // Not used.
	vec4 previous_w;
}
params;

layout(set = 0, binding = 19) uniform texture2D history; // The light found in the previous frame.
layout(set = 0, binding = 22) uniform texture2D last_frame; // The whole picture, including direct light.

#define MAX_LIGHT_SAMPLES 2
#include "probe_gi_light_inc.glsl"

// The distance between the probes that are used at a position, relative to the camera.
float probe_spacing(vec3 position) {
	for (uint i = 0; i < probe_gi.cascade_count; i++) {
		float spacing = probe_gi.cascades[i].spacing;
		if (probe_gi_cascade_weight(position - probe_gi.cascades[i].origin_from_camera, spacing) > 0.0) {
			return spacing;
		}
	}
	return 0.0;
}

// Where a position in world space was in the previous frame. Returns false if it was not visible.
bool previous_uv(vec4 position, out vec2 uv) {
	float w = dot(params.previous_w, position);
	uv = vec2(dot(params.previous_x, position), dot(params.previous_y, position)) / max(w, 1e-6) * 0.5 + 0.5;
	return w > 0.0 && all(greaterThan(uv, vec2(0.0))) && all(lessThan(uv, vec2(1.0)));
}

#define SCREEN_STEPS 12

// Follows a ray through the depth buffer, in view space. Returns if something blocks it, and the light that comes from there.
bool trace_screen(mat4 projection, vec3 origin, vec3 direction, float pixel_size, float max_distance, out vec3 light) {
	light = vec3(0.0);
	float growth = pow(max(max_distance / pixel_size, 1.0), 1.0 / float(SCREEN_STEPS));
	// The steps grow with the distance, and start at a random point so nothing is always skipped.
	float t = pixel_size * pow(growth, rand());
	vec4 clip_origin = projection * vec4(origin, 1.0);
	vec4 clip_direction = projection * vec4(direction, 0.0);
	mat4 inv_projection = scene_data.inv_projection[params.view_index];
	for (int i = 0; i < SCREEN_STEPS; i++, t *= growth) {
		vec3 position = origin + direction * t;
		vec4 clip = clip_origin + clip_direction * t;
		if (clip.w <= 0.0) {
			return false;
		}
		vec2 ndc = clip.xy / clip.w;
		if (any(greaterThanEqual(abs(ndc), vec2(1.0)))) {
			return false;
		}
		ivec2 pixel = ivec2((ndc * 0.5 + 0.5) * vec2(scene_data.screen_size));
		float depth = texelFetch(depth_buffer, pixel, 0).r;
		if (depth <= 0.0) {
			continue;
		}
		// Only the depth decides how far it is.
		float surface_z = (inv_projection[2].z * depth + inv_projection[3].z) / (inv_projection[2].w * depth + inv_projection[3].w);
		float behind = surface_z - position.z;
		// The thickness of what is there is unknown. Assume that larger things are thicker.
		if (behind > pixel_size * 0.2 && behind < max(t, pixel_size * 2.0)) {
			vec2 uv;
			if (dot(texelFetch(normal_roughness_buffer, pixel, 0).xyz * 2.0 - 1.0, direction) > 0.0) {
				// The ray comes from the other side, which the camera can't see. The visible side can be much brighter, like the roof of
				// a house in a dark street. Light it here, and assume that the indirect light is about the same as where the ray started.
				if (!previous_uv(scene_data.cam_transform * vec4(origin, 1.0), uv)) {
					return false;
				}
				vec3 normal = -(mat3(scene_data.cam_transform) * direction);
				vec3 albedo;
				vec3 emission;
				uint facing;
				fetch_material((scene_data.cam_transform * vec4(position, 1.0)).xyz, normal, albedo, emission, facing);
				// This position can be inside of the geometry, but the previous one isn't.
				vec3 free_position = (scene_data.cam_transform * vec4(origin + direction * (i > 0 ? t / growth : 0.0), 1.0)).xyz;
				light = textureLod(sampler2D(history, probe_gi_sampler), uv, 0.0).rgb / max(probe_gi.energy, 1e-6);
				light = emission + albedo * (light + direct_light(free_position, normal));
				return true;
			}
			position.z += behind;
			if (!previous_uv(scene_data.cam_transform * vec4(position, 1.0), uv)) {
				return false; // Its light isn't known.
			}
			light = textureLod(sampler2D(last_frame, probe_gi_sampler), uv, 0.0).rgb;
			return true;
		}
	}
	return false;
}

void main() {
	ivec2 store_pos = ivec2(gl_GlobalInvocationID.xy);
	ivec2 pos = sc_half_res ? store_pos << 1 : store_pos;
	if (any(greaterThanEqual(pos, scene_data.screen_size))) {
		return;
	}

	vec4 noisy = vec4(0.0);
	vec4 reflection = vec4(0.0);

	float depth = texelFetch(depth_buffer, pos, 0).r;
	vec3 view_normal = texelFetch(normal_roughness_buffer, pos, 0).xyz * 2.0 - 1.0;
	if (depth > 0.0 && dot(view_normal, view_normal) > 0.0002) { // Encoded normals have any length, but are zero in the background.
		vec4 vertex = scene_data.inv_projection[params.view_index] * vec4((vec2(pos) + 0.5) / vec2(scene_data.screen_size) * 2.0 - 1.0, depth, 1.0);
		vertex.xyz /= vertex.w;
		float pixel_size = abs(scene_data.inv_projection[params.view_index][1][1] / vertex.w) * 2.0 / float(scene_data.screen_size.y);

		mat3 to_world = mat3(scene_data.cam_transform);
		vec3 position = to_world * vertex.xyz; // Relative to the camera.
		view_normal = normalize(view_normal);
		vec3 normal = normalize(to_world * view_normal);
		vec3 view = normalize(to_world * (vertex.xyz - scene_data.eye_offset[params.view_index].xyz));

		rng_state = uint(pos.x + pos.y * scene_data.screen_size.x) * 1664525u + params.view_index * 7919u;
		rand();
		// The same pixel goes through an evenly distributed sequence, starting from a random point.
		vec2 u = fract(vec2(rand(), rand()) + float(params.frame & 4095) * vec2(0.75487766625, 0.56984029100));
		rng_state += params.frame * 26699u;

		// Evenly distributed, but more of them where they contribute more.
		float phi = 6.28318530718 * u.x;
		float z = u.y * 2.0 - 1.0;
		vec3 view_direction = normalize(view_normal * 1.0001 + vec3(vec2(cos(phi), sin(phi)) * sqrt(1.0 - z * z), z));

		// Further away than the next probe, the probes know better.
		float spacing = probe_spacing(position);
		vec3 light;
		bool blocked = trace_screen(inverse(scene_data.inv_projection[params.view_index]), vertex.xyz + view_normal * pixel_size * 1.5, view_direction, pixel_size, spacing, light);

		// The position comes from the depth buffer, so it's less precise further away.
		position += (normal - view) * (length(position) * 0.002 + spacing * 0.005);
		// No traced reflections yet, the specular light is only right for rough surfaces.
		vec3 specular;
		probe_gi_direction = to_world * view_direction;
		vec4 probes = probe_gi_sample(0, position, true, normal, reflect(view, normal), !blocked, specular);

		if (probes.a > 0.0) {
			noisy = vec4(min((blocked ? light : probes.rgb / probes.a) * probe_gi.energy, vec3(1000.0)), 1.0);

			// The denoised diffuse light is multiplied back at the end.
			reflection.rgb = min(specular / max(dot(probe_gi_estimate, vec3(0.2126, 0.7152, 0.0722)), 1e-6), vec3(8.0));
			reflection.a = probes.a;
		}
	}

	imageStore(ambient_buffer, store_pos, noisy);
	imageStore(reflection_buffer, store_pos, reflection);
}
