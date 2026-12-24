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

// Traces a short ray from each pixel, which finds the nearby light and shadows that the probes are too far apart to know about.
// Past the end of the ray, the light comes from the probes. The result is noisy, see probe_gi_denoise.glsl.
//
// With MODE_CORRECTION, only one pixel of each block is traced, to know how wrong the light found without rays is.
// See probe_gi_correction.glsl.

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
#ifdef MODE_CORRECTION
layout(set = 0, binding = 15) uniform texture2D noisy_buffer;
#else
layout(rgba16f, set = 0, binding = 15) uniform restrict writeonly image2D noisy_buffer;
#endif
#ifndef MODE_CORRECTION
layout(rgba16f, set = 0, binding = 16) uniform restrict writeonly image2D reflection_buffer;
#endif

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

	// Rows of a matrix from world space to the screen of the previous frame.
	vec4 previous_x;
	vec4 previous_y;
	vec4 previous_depth;
	vec4 previous_w;
}
params;

layout(set = 0, binding = 19) uniform texture2D history; // The light found in the previous frame.
layout(set = 0, binding = 20) uniform utexture2D history_surface; // See probe_gi_surface_inc.glsl.

#ifdef MODE_CORRECTION
layout(set = 0, binding = 21) uniform texture2D previous_exact_light; // A is how many frames were averaged.
layout(set = 0, binding = 22) uniform texture2D previous_rough_light;
layout(set = 0, binding = 23) uniform utexture2D previous_surface;
layout(rgba16f, set = 0, binding = 24) uniform restrict writeonly image2D dest_exact_light;
layout(rgba16f, set = 0, binding = 25) uniform restrict writeonly image2D dest_rough_light;
layout(r32ui, set = 0, binding = 26) uniform restrict writeonly uimage2D dest_surface;
#endif

#include "probe_gi_surface_inc.glsl"

// Most of what the rays hit was visible in the previous frame, where the light is known much more precisely than in the probes.
bool screen_light(vec3 position, vec3 normal, out vec3 light) {
	vec4 world = vec4(position, 1.0);
	float w = dot(params.previous_w, world);
	if (w <= 0.0) {
		return false;
	}
	vec2 uv = vec2(dot(params.previous_x, world), dot(params.previous_y, world)) / w * 0.5 + 0.5;
	if (any(lessThan(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) {
		return false;
	}
	// The pixels of the half resolution buffers are where they were sampled, not at the center of the area they cover.
	ivec2 pixel = ivec2(sc_half_res ? uv * vec2(scene_data.screen_size) * 0.5 + 0.25 : uv * vec2(scene_data.screen_size));
	pixel = min(pixel, textureSize(history, 0) - 1);
	uint surface = texelFetch(history_surface, pixel, 0).r;
	vec4 color = texelFetch(history, pixel, 0);
	if (surface == 0 || color.a <= 0.0) {
		return false;
	}
	float depth = dot(params.previous_depth, world);
	vec3 depth_normal = normalize(params.previous_depth.xyz);
	float tolerance = depth * 0.003 / max(abs(dot(depth_normal, normal)), 0.1);
	if (abs(unpack_depth(surface) - depth) > tolerance || dot(unpack_normal(surface), normal) < 0.7) {
		return false; // Hidden behind something else.
	}
	light = color.rgb / max(probe_gi.energy, 1e-6);
	return true;
}

#define MAX_LIGHT_SAMPLES 2
#include "probe_gi_light_inc.glsl"

#define MAX_BOUNCES 4

// The distance between the probes that are used at a position.
float probe_spacing(vec3 position) {
	for (uint i = params.cascade; i < probe_gi.cascade_count; i++) {
		float spacing = probe_gi.cascades[i].spacing;
		if (probe_gi_cascade_weight(position - probe_gi.cascades[i].origin, spacing) > 0.0) {
			return spacing;
		}
	}
	return 0.0;
}

// The light that a ray brings back, including previous bounces.
vec3 trace_bounces(Hit hit, vec3 origin, vec3 direction) {
	vec3 light = vec3(0.0);
	vec3 throughput = vec3(1.0);
	for (int i = 1;; i++) {
		if (!hit.hit) {
			return light + throughput * sky_light(direction);
		} else if (hit.back_face) {
			return light;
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

		vec3 previous_bounces;
		if (screen_light(hit.position, hit.normal, previous_bounces)) {
			return light + throughput * previous_bounces;
		}
		// The probes don't know how dark it is between surfaces that are closer to each other than the probes.
		// Keep following the light there, like in narrow streets.
		if (i == MAX_BOUNCES || distance(hit.position, origin) > probe_spacing(hit.position)) {
			vec3 specular;
			return light + throughput * probe_gi_sample(params.cascade, hit.position, false, hit.normal, hit.normal, true, specular).rgb;
		}
		origin = hit.position;
		direction = random_diffuse_direction(hit.normal);
		hit = trace_ray(origin + hit.normal * (0.001 + 0.00001 * length(origin)), direction, FAR);
	}
}

#ifdef MODE_CORRECTION
// Averages the light with the previous frames.
void store_correction(ivec2 texel, vec3 position, vec3 normal, float pixel_size, vec3 view, vec3 exact, vec3 rough) {
	vec4 world = vec4(position, 1.0);
	float w = dot(params.previous_w, world);
	vec4 history_exact = vec4(0.0);
	vec3 history_rough = vec3(0.0);
	float total = 0.0;
	if (w > 0.0) {
		vec2 pixel = (vec2(dot(params.previous_x, world), dot(params.previous_y, world)) / w * 0.5 + 0.5) * vec2(scene_data.screen_size) - 0.5;
		pixel = ((sc_half_res ? pixel * 0.5 : pixel) - float(CORRECTION_BLOCK_SIZE / 2)) / float(CORRECTION_BLOCK_SIZE);
		ivec2 base = ivec2(floor(pixel));
		vec2 alpha = pixel - vec2(base);
		float depth = dot(params.previous_depth, world);
		// Neighbor texels of a surface seen from the side have very different depths.
		float tolerance = (depth * 0.003 + pixel_size * float(CORRECTION_BLOCK_SIZE) * (sc_half_res ? 2.0 : 1.0)) / max(-dot(view, normal), 0.1);
		for (int i = 0; i < 4; i++) {
			ivec2 offset = (ivec2(i) >> ivec2(0, 1)) & 1;
			ivec2 p = base + offset;
			if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, textureSize(previous_surface, 0)))) {
				continue;
			}
			uint surface = texelFetch(previous_surface, p, 0).r;
			if (surface == 0 || abs(unpack_depth(surface) - depth) > tolerance || dot(unpack_normal(surface), normal) < 0.8) {
				continue; // Another surface was here.
			}
			vec2 weights = mix(1.0 - alpha, alpha, vec2(offset));
			float weight = weights.x * weights.y;
			history_exact += texelFetch(previous_exact_light, p, 0) * weight;
			history_rough += texelFetch(previous_rough_light, p, 0).rgb * weight;
			total += weight;
		}
	}
	float frames = 1.0;
	if (total > 0.01) {
		frames = min(history_exact.a / total + 1.0, float(CORRECTION_MAX_FRAMES));
		exact = mix(history_exact.rgb / total, exact, 1.0 / frames);
		rough = mix(history_rough / total, rough, 1.0 / frames);
	}
	imageStore(dest_exact_light, texel, vec4(exact, frames));
	imageStore(dest_rough_light, texel, vec4(rough, 1.0));
	imageStore(dest_surface, texel, uvec4(pack_surface(dot(position - scene_data.cam_transform[3].xyz, -scene_data.cam_transform[2].xyz), normal)));
}
#endif

void main() {
#ifdef MODE_CORRECTION
	ivec2 texel = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(texel, imageSize(dest_surface)))) {
		return;
	}
	imageStore(dest_exact_light, texel, vec4(0.0));
	imageStore(dest_rough_light, texel, vec4(0.0));
	imageStore(dest_surface, texel, uvec4(0));
	ivec2 store_pos = texel * CORRECTION_BLOCK_SIZE + CORRECTION_BLOCK_SIZE / 2;
#else
	ivec2 store_pos = ivec2(gl_GlobalInvocationID.xy);
#endif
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

#ifdef MODE_CORRECTION
		const float ray_length = FAR;
		vec4 estimate = texelFetch(noisy_buffer, store_pos, 0);
#else
		const float ray_length = params.ray_length;
		// Only used for its alpha and to relate the diffuse and specular light, so it doesn't need to be exact.
		vec3 specular;
		vec4 estimate = probe_gi_sample(0, position, true, normal, reflect(view, normal), false, specular);
#endif

		if (estimate.a > 0.0) {
			// Evenly distributed, but more of them where they contribute more.
			float phi = 6.28318530718 * u.x;
			float z = u.y * 2.0 - 1.0;
			vec3 direction = normalize(normal * 1.0001 + vec3(vec2(cos(phi), sin(phi)) * sqrt(1.0 - z * z), z));

			// The depth may not be from the center of the pixel (because of MSAA or TAA), which can put the position below the surface.
			// Moving it far enough from the surface leaks light at a distance, so find the exact point with a ray instead.
			vec3 origin = position + scene_data.cam_transform[3].xyz;
			float margin = pixel_size * 4.0 / max(-dot(view, normal), 0.05) + 0.01;
			Hit surface = trace_ray(origin - view * margin, view, margin * 2.0);
			if (surface.hit) {
				origin = surface.position + surface.normal * (0.001 + 0.00001 * length(surface.position));
			} else {
				// Not part of the ray traced scene.
				origin += (normal - view) * (0.001 + pixel_size * 0.75);
			}
			Hit hit = trace_ray(origin, direction, min(ray_length, FAR));
			if (hit.hit || ray_length >= FAR) {
				noisy.rgb = trace_bounces(hit, origin, direction);
			} else {
				vec3 unused;
				vec4 far = probe_gi_sample(0, origin + direction * ray_length, false, direction, direction, true, unused);
				noisy.rgb = far.a > 0.0 ? far.rgb / far.a : estimate.rgb / estimate.a;
			}
			noisy.rgb = min(noisy.rgb * probe_gi.energy, vec3(1000.0));
			noisy.a = 1.0;

#ifdef MODE_CORRECTION
			store_correction(texel, position + scene_data.cam_transform[3].xyz, normal, pixel_size, view, noisy.rgb, estimate.rgb);
#else
			// The denoised diffuse light is multiplied back at the end.
			reflection.rgb = min(specular / max(dot(estimate.rgb, vec3(0.2126, 0.7152, 0.0722)), 1e-6), vec3(8.0));
			reflection.a = estimate.a;
#endif
		}
	}

#ifndef MODE_CORRECTION
	imageStore(noisy_buffer, store_pos, noisy);
	imageStore(reflection_buffer, store_pos, reflection);
#endif
}
