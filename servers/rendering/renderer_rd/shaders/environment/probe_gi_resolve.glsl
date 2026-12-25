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
// What is still wrong is corrected by probe_gi_correction.glsl.
//
// With MODE_CORRECTION, only one pixel of each block is traced, but more precisely and further away with the voxels. That's too slow
// and noisy for every pixel. It's not used with hardware ray tracing, see probe_gi_short_rays.glsl.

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
#ifdef MODE_CORRECTION
layout(set = 0, binding = 15) uniform texture2D ambient_buffer;
#else
layout(rgba16f, set = 0, binding = 15) uniform restrict writeonly image2D ambient_buffer;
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
	float pad;

	// Rows of a matrix from world space to the screen of the previous frame.
	vec4 previous_x;
	vec4 previous_y;
	vec4 previous_depth;
	vec4 previous_w;
}
params;

layout(set = 0, binding = 19) uniform texture2D history; // The light found in the previous frame.
layout(set = 0, binding = 20) uniform utexture2D history_surface; // See probe_gi_surface_inc.glsl.
layout(set = 0, binding = 22) uniform texture2D last_frame; // The whole picture, including direct light.

#include "probe_gi_surface_inc.glsl"

#define MAX_LIGHT_SAMPLES 2
#ifndef TRACE_HARDWARE
#define SCREEN_SHADOWS // The voxels are too large for the shadows between them.
#define SHADOW_MAPS // They are even better, where there are any.
#include "probe_gi_shadow_map_inc.glsl"
#endif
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

// Where a surface in world space was in the previous frame. Returns false if it was not visible.
bool previous_uv(vec4 position, vec3 normal, float pixel_size, out vec2 uv) {
	float w = dot(params.previous_w, position);
	uv = vec2(dot(params.previous_x, position), dot(params.previous_y, position)) / max(w, 1e-6) * 0.5 + 0.5;
	if (w <= 0.0 || any(lessThanEqual(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) {
		return false;
	}
	// The pixels of the half resolution buffers are where they were sampled, not at the center of the area they cover.
	ivec2 pixel = ivec2(sc_half_res ? uv * vec2(scene_data.screen_size) * 0.5 + 0.25 : uv * vec2(scene_data.screen_size));
	uint surface = texelFetch(history_surface, min(pixel, textureSize(history_surface, 0) - 1), 0).r;
	if (surface == 0) {
		return false;
	}
	// The previous depth is from another point of the pixel, which matters more when the surface is seen from the side.
	float depth = dot(params.previous_depth, position);
	float slope = max(abs(dot(normalize(params.previous_depth.xyz), normal)), 0.1);
	float tolerance = (depth * 0.003 + pixel_size * (sc_half_res ? 3.0 : 1.5)) / slope;
	// Something else can have been there, like what hid this surface before the camera moved.
	return abs(unpack_depth(surface) - depth) <= tolerance && dot(unpack_normal(surface), normal) >= 0.7;
}

#ifdef MODE_CORRECTION
#define SCREEN_STEPS 64
#else
#define SCREEN_STEPS 20
#endif
#define SCREEN_SHADOW_STEPS 12
#define SCREEN_REFINE_STEPS 4

mat4 screen_projection; // From view space to the depth buffer.

struct ScreenRay {
	vec3 origin; // In view space, like the direction.
	vec3 direction;
	vec4 clip_origin;
	vec4 clip_direction;
	float pixel_size; // At the origin.
};

ScreenRay screen_ray(vec3 origin, vec3 direction, float pixel_size) {
	return ScreenRay(origin, direction, screen_projection * vec4(origin, 1.0), screen_projection * vec4(direction, 0.0), pixel_size);
}

// How far a point of the ray is behind what the camera sees there. Negative if it's in front. Returns false if it's not on the screen.
bool screen_ray_behind(ScreenRay ray, float t, out vec2 ndc, out float depth, out float behind) {
	vec4 clip = ray.clip_origin + ray.clip_direction * t;
	ndc = clip.xy / clip.w;
	if (clip.w <= 0.0 || any(greaterThanEqual(abs(ndc), vec2(1.0)))) {
		return false;
	}
	depth = texelFetch(depth_buffer, ivec2((ndc * 0.5 + 0.5) * vec2(scene_data.screen_size)), 0).r;
	behind = -FAR;
	if (depth > 0.0) {
		// Only the depth decides how far it is.
		mat4 inv_projection = scene_data.inv_projection[params.view_index];
		float surface_z = (inv_projection[2].z * depth + inv_projection[3].z) / (inv_projection[2].w * depth + inv_projection[3].w);
		behind = surface_z - (ray.origin.z + ray.direction.z * t);
	}
	return true;
}

#ifdef MODE_CORRECTION
float known = 0.0; // Until where the last ray was certainly free, as what is behind something is not known.
#endif

// Follows a ray until something blocks it. That happened between the free and the blocked distance.
bool march_screen(ScreenRay ray, float max_distance, int steps, out float free, out float blocked, out vec2 ndc, out float depth) {
	// The steps grow with the distance, and start at a random point so nothing is always skipped.
	float growth = pow(max(max_distance / ray.pixel_size, 1.0), 1.0 / float(steps));
	free = 0.0;
	blocked = ray.pixel_size * pow(growth, rand());
#ifdef MODE_CORRECTION
	bool visible = true;
	known = 0.0;
#endif
	for (int i = 0; i < steps; i++) {
		float behind;
		if (!screen_ray_behind(ray, blocked, ndc, depth, behind)) {
			return false;
		}
		// The thickness of what is there is unknown. Assume that larger things are thicker.
		if (behind > ray.pixel_size * 0.2 && behind < max(blocked, ray.pixel_size * 2.0)) {
			return true;
		}
#ifdef MODE_CORRECTION
		visible = visible && behind <= ray.pixel_size * 0.2;
		known = visible ? blocked : known;
#endif
		free = blocked;
		blocked *= growth;
	}
	return false;
}

#ifdef SCREEN_SHADOWS
bool screen_shadow(vec3 position, vec3 direction, float dist) {
	mat3 to_view = transpose(mat3(scene_data.cam_transform));
	vec3 relative = position - scene_data.cam_transform[3].xyz;
	ScreenRay ray = screen_ray(to_view * relative, to_view * direction, 0.0);
	ray.pixel_size = abs(scene_data.inv_projection[params.view_index][1][1] * ray.clip_origin.w) * 2.0 / float(scene_data.screen_size.y);
	float free;
	float blocked;
	vec2 ndc;
	float depth;
	return march_screen(ray, min(dist, probe_spacing(relative)), SCREEN_SHADOW_STEPS, free, blocked, ndc, depth);
}
#endif

#ifdef MODE_CORRECTION
// Follows a ray further away, from a distance where it's known to be free.
vec3 trace_voxels(vec3 origin, vec3 normal, vec3 direction, float dist) {
	float cell_size = probe_gi.cascades[min(voxel_cascade(0, origin), probe_gi.cascade_count - 1)].cell_size;
	// Leave the voxels of the surface where it started.
	Hit hit = trace_ray(origin + direction * max(dist, cell_size * 2.0) + normal * cell_size, direction, FAR);
	if (hit.hit) {
		probe_gi_direction = random_diffuse_direction(hit.normal);
	}
	vec3 light = hit_radiance(hit, direction);
	return light;
}

#include "probe_gi_store_correction_inc.glsl"
#endif

// Follows a ray from a surface through the depth buffer, in view space. Returns if something blocks it, and the light that comes from there.
bool trace_screen(vec3 vertex, vec3 vertex_normal, vec3 direction, float pixel_size, float max_distance, out vec3 light) {
	light = vec3(0.0);
	vec3 origin = vertex + vertex_normal * pixel_size * 1.5;
	ScreenRay ray = screen_ray(origin, direction, pixel_size);
	float free;
	float blocked;
	vec2 ndc;
	float depth;
	if (!march_screen(ray, max_distance, SCREEN_STEPS, free, blocked, ndc, depth)) {
		return false;
	}

	// The steps are large, so find where the ray went behind it.
	for (int i = 0; i < SCREEN_REFINE_STEPS && free > 0.0; i++) {
		float middle = (free + blocked) * 0.5;
		vec2 middle_ndc;
		float middle_depth;
		float behind;
		if (screen_ray_behind(ray, middle, middle_ndc, middle_depth, behind) && behind > pixel_size * 0.2) {
			blocked = middle;
			ndc = middle_ndc;
			depth = middle_depth;
		} else {
			free = middle;
		}
	}

	vec4 surface = scene_data.inv_projection[params.view_index] * vec4(ndc, depth, 1.0);
	float surface_pixel_size = abs(scene_data.inv_projection[params.view_index][1][1] / surface.w) * 2.0 / float(scene_data.screen_size.y);
	surface /= surface.w;
	vec4 normal_roughness = texelFetch(normal_roughness_buffer, ivec2((ndc * 0.5 + 0.5) * vec2(scene_data.screen_size)), 0);
	vec3 normal = normal_roughness.xyz * 2.0 - 1.0;
	vec2 uv;
	vec3 material_position;
	vec3 light_position;
	if (dot(normal, direction) <= 0.0 && dot(normal, origin - surface.xyz) >= 0.0) {
		normal = normalize(normal);
		if (!previous_uv(scene_data.cam_transform * surface, mat3(scene_data.cam_transform) * normal, surface_pixel_size, uv)) {
			return false; // Its light isn't known.
		}
		float roughness = normal_roughness.a > 0.5 ? 1.0 - normal_roughness.a : normal_roughness.a; // See scene_forward_clustered.glsl.
		roughness *= 255.0 / 127.0;
		if (roughness > 0.6 + 0.2 * rand()) {
			light = textureLod(sampler2D(last_frame, probe_gi_sampler), uv, 0.0).rgb;
			return true;
		}
		// The picture includes reflections that only the camera sees, which can be much brighter than the diffuse light. So light it here.
		material_position = surface.xyz;
		light_position = surface.xyz + normal * surface_pixel_size * 1.5;
	} else {
		// The ray started behind the visible side or comes from the other one, so it hits something the camera can't see. The visible
		// side can be much brighter, like the roof of a house in a dark street. Light it here, and assume that the indirect light is
		// about the same as where the ray started.
		if (!previous_uv(scene_data.cam_transform * vec4(vertex, 1.0), mat3(scene_data.cam_transform) * vertex_normal, pixel_size, uv)) {
			return false;
		}
#ifdef MODE_CORRECTION
		normal = random_diffuse_direction(-direction); // Rays rarely hit surfaces that are seen from the side.
#else
		normal = -direction;
#endif
		material_position = origin + direction * blocked;
		light_position = origin + direction * free; // The blocked position can be inside of the geometry.
	}

#ifdef SHADOW_MAPS
	shadow_bias = surface_pixel_size;
#endif
	normal = mat3(scene_data.cam_transform) * normal;
	vec3 albedo;
	vec3 emission;
	uint facing;
	fetch_material((scene_data.cam_transform * vec4(material_position, 1.0)).xyz, normal, albedo, emission, facing);
	light = textureLod(sampler2D(history, probe_gi_sampler), uv, 0.0).rgb / max(probe_gi.energy, 1e-6);
	light = emission + albedo * (light + direct_light((scene_data.cam_transform * vec4(light_position, 1.0)).xyz, normal));
	return true;
}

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
		screen_projection = inverse(scene_data.inv_projection[params.view_index]);
		bool blocked = trace_screen(vertex.xyz, view_normal, view_direction, pixel_size, spacing, light);

#ifdef MODE_CORRECTION
		vec4 rough = texelFetch(ambient_buffer, store_pos, 0);
		if (rough.a > 0.0) {
			vec3 world = (scene_data.cam_transform * vec4(vertex.xyz, 1.0)).xyz;
			if (!blocked) {
				light = trace_voxels(world, normal, to_world * view_direction, known);
			}
			store_correction(texel, world, normal, pixel_size, view, min(light * probe_gi.energy, vec3(1000.0)), rough.rgb);
		}
#else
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
#endif
	}

#ifndef MODE_CORRECTION
	imageStore(ambient_buffer, store_pos, noisy);
	imageStore(reflection_buffer, store_pos, reflection);
#endif
}
