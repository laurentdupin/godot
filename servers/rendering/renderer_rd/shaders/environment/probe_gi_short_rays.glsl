#[compute]

#version 460

#VERSION_DEFINES

#extension GL_EXT_samplerless_texture_functions : require

#ifdef TRACE_HARDWARE
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#endif

// Traces a short ray from each pixel, which finds the nearby light and shadows that the probes are too far apart to know about.
// Past the end of the ray, the light comes from the probes. The result is noisy, see probe_gi_denoise.glsl.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(constant_id = 0) const bool sc_half_res = false;

#define PROBE_GI_SAMPLE
#define PROBE_GI_SPECULAR
#define PROBE_GI_VISIBILITY
#define PROBE_GI_VISIBILITY_RANDOM
#define PROBE_GI_VISIBILITY_EXACT
#include "probe_gi_inc.glsl"
#include "probe_gi_voxel_inc.glsl"

layout(set = 0, binding = 14) uniform texture2D normal_roughness_buffer;
layout(rgba16f, set = 0, binding = 15) uniform restrict writeonly image2D noisy_buffer;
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
	float ray_length;
}
params;

#define MAX_LIGHT_SAMPLES 2
#include "probe_gi_light_inc.glsl"

void main() {
	ivec2 store_pos = ivec2(gl_GlobalInvocationID.xy);
	ivec2 pos = sc_half_res ? store_pos << 1 : store_pos;
	if (any(greaterThanEqual(pos, scene_data.screen_size))) {
		return;
	}

	vec4 noisy = vec4(0.0);
	vec4 reflection = vec4(0.0);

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

		rng_state = uint(pos.x + pos.y * scene_data.screen_size.x) * 1664525u + params.view_index * 7919u;
		rand();
		// The same pixel goes through an evenly distributed sequence, starting from a random point.
		vec2 u = fract(vec2(rand(), rand()) + float(params.frame & 4095) * vec2(0.75487766625, 0.56984029100));
		rng_state += params.frame * 26699u;

		// Only used for its alpha and to relate the diffuse and specular light, so it doesn't need to be exact.
		vec3 specular;
		vec4 estimate = probe_gi_sample(0, position, true, normal, reflect(view, normal), false, specular);

		if (estimate.a > 0.0) {
			// Evenly distributed, but more of them where they contribute more.
			float phi = 6.28318530718 * u.x;
			float z = u.y * 2.0 - 1.0;
			vec3 direction = normalize(normal * 1.0001 + vec3(vec2(cos(phi), sin(phi)) * sqrt(1.0 - z * z), z));

			// The depth may not be from the center of the pixel (because of MSAA or TAA), which can put the position below the surface.
			vec3 origin = position + scene_data.cam_transform[3].xyz + (normal - view) * (0.001 + pixel_size * 0.75);
			Hit hit = trace_ray(origin, direction, params.ray_length);
			if (hit.hit) {
				noisy.rgb = hit_radiance(hit, direction);
			} else {
				vec3 unused;
				vec4 far = probe_gi_sample(0, origin + direction * params.ray_length, false, direction, direction, true, unused);
				noisy.rgb = far.a > 0.0 ? far.rgb / far.a : estimate.rgb / estimate.a;
			}
			noisy.rgb = min(noisy.rgb * probe_gi.energy, vec3(1000.0));
			noisy.a = 1.0;

			// The denoised diffuse light is multiplied back at the end.
			reflection.rgb = min(specular / max(dot(estimate.rgb, vec3(0.2126, 0.7152, 0.0722)), 1e-6), vec3(8.0));
			reflection.a = estimate.a;
		}
	}

	imageStore(noisy_buffer, store_pos, noisy);
	imageStore(reflection_buffer, store_pos, reflection);
}
