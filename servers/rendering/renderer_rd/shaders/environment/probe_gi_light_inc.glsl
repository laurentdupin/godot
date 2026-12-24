// Tracing and lighting shared by the Probe GI passes. Needs probe_gi_inc.glsl, probe_gi_voxel_inc.glsl and the push constant.

#include "../oct_inc.glsl"

layout(set = 0, binding = 5) uniform utexture3D voxel_albedo; // RGB555 and a solid bit.
layout(set = 0, binding = 6) uniform utexture3D voxel_emission; // RGBE8985.
layout(set = 0, binding = 7) uniform utexture3D voxel_emission_aniso; // 5 bits for each of the 6 directions.

layout(set = 0, binding = 12) uniform utexture3D voxel_facing; // A bit for each of the 6 directions the geometry faces.

#define LIGHT_TYPE_DIRECTIONAL 0
#define LIGHT_TYPE_OMNI 1
#define LIGHT_TYPE_SPOT 2
#define LIGHT_TYPE_AREA 3

struct Light {
	vec3 color;
	float energy;

	vec3 direction;
	bool has_shadow;

	vec3 position;
	float attenuation;

	uint type;
	float cos_spot_angle;
	float inv_spot_attenuation;
	float radius;

	vec4 area_width;
	vec4 area_height;
};

layout(set = 0, binding = 9, std140) restrict readonly buffer Lights {
	Light data[];
}
lights;

#ifdef TRACE_HARDWARE

layout(set = 0, binding = 10) uniform accelerationStructureEXT scene;

struct Instance {
	uvec2 vertex_address;
	uvec2 index_address; // 0 if not indexed.
	uint flags;
	uint pad0;
	uint pad1;
	uint pad2;
};

#define INSTANCE_FLAG_TWO_SIDED 1
#define INSTANCE_FLAG_COMPRESSED 2 // 16 bit unorm positions.
#define INSTANCE_FLAG_INDEX_16 4
#define INSTANCE_FLAG_CULL_FRONT 8

layout(set = 0, binding = 11, std430) restrict readonly buffer Instances {
	Instance data[];
}
instances;

layout(buffer_reference, std430, buffer_reference_align = 4) readonly buffer UintData {
	uint v[];
};

#endif

#ifdef USE_RADIANCE_OCTMAP_ARRAY
layout(set = 1, binding = 0) uniform texture2DArray sky_radiance;
#else
layout(set = 1, binding = 0) uniform texture2D sky_radiance;
#endif
layout(set = 1, binding = 1) uniform sampler sky_sampler;

#define SKY_MODE_NONE 0
#define SKY_MODE_COLOR 1
#define SKY_MODE_SKY 2

#ifndef MAX_LIGHT_SAMPLES
#define MAX_LIGHT_SAMPLES 8
#endif

struct Hit {
	bool hit;
	bool back_face;
	float dist;
	vec3 position;
	vec3 normal; // Towards the ray origin.
};

uint rng_state;

float rand() {
	rng_state = rng_state * 747796405u + 2891336453u;
	uint word = ((rng_state >> ((rng_state >> 28u) + 4u)) ^ rng_state) * 277803737u;
	return float(((word >> 22u) ^ word) >> 8) / 16777216.0;
}

bool fetch_voxel(ivec3 voxel, uint cascade, vec3 normal, inout vec3 albedo, inout vec3 emission, inout uint facing) {
	if (any(lessThan(voxel, ivec3(0))) || any(greaterThanEqual(voxel, ivec3(VOXEL_GRID)))) {
		return false;
	}
	voxel.z += int(cascade) * VOXEL_GRID;
	uint a = texelFetch(voxel_albedo, voxel, 0).r;
	if ((a & 1) == 0) {
		return false;
	}
	facing = texelFetch(voxel_facing, voxel, 0).r;
	albedo = vec3((uvec3(a) >> uvec3(11, 6, 1)) & 0x1F) / 31.0;

	uint rgbe = texelFetch(voxel_emission, voxel, 0).r & 0x3FFFFFFF;
	if (rgbe != 0) {
		vec3 light = vec3(float((rgbe & 0xFF) << 1), float((rgbe >> 8) & 0x1FF), float(((rgbe >> 17) & 0xFF) << 1)) * exp2(float((rgbe >> 25) & 0x1F) - 24.0);
		uint aniso = texelFetch(voxel_emission_aniso, voxel, 0).r;
		vec3 positive = vec3((uvec3(aniso) >> uvec3(0, 5, 10)) & 0x1F) / 31.0;
		vec3 negative = vec3((uvec3(aniso) >> uvec3(15, 20, 25)) & 0x1F) / 31.0;
		emission = light * (dot(max(normal, 0.0), positive) + dot(max(-normal, 0.0), negative));
	}
	return true;
}

// The voxels are the material cache for both tracing methods, so any material works.
void fetch_material(vec3 position, vec3 normal, out vec3 albedo, out vec3 emission, out uint facing) {
	facing = 0;
	albedo = vec3(0.5); // Used by geometry that is not voxelized.
	emission = vec3(0.0);
	uint cascade = voxel_cascade(params.cascade, position);
	if (cascade == probe_gi.cascade_count) {
		return;
	}
	vec3 voxel = to_voxel(cascade, position);
	// The surface may have been rounded to the voxel at either side.
	const float offsets[4] = float[](-0.25, -0.75, 0.5, -1.25);
	for (int i = 0; i < 4; i++) {
		if (fetch_voxel(ivec3(floor(voxel + normal * offsets[i])), cascade, normal, albedo, emission, facing)) {
			return;
		}
	}
	const ivec3 neighbors[6] = ivec3[](ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1));
	for (int i = 0; i < 6; i++) {
		if (fetch_voxel(ivec3(floor(voxel)) + neighbors[i], cascade, normal, albedo, emission, facing)) {
			return;
		}
	}
}

#ifdef TRACE_HARDWARE

vec3 fetch_vertex(Instance instance, uint index) {
	UintData vertices = UintData(instance.vertex_address);
	if (bool(instance.flags & INSTANCE_FLAG_COMPRESSED)) {
		return vec3(unpackUnorm2x16(vertices.v[index * 2]), unpackUnorm2x16(vertices.v[index * 2 + 1]).x);
	}
	return uintBitsToFloat(uvec3(vertices.v[index * 3], vertices.v[index * 3 + 1], vertices.v[index * 3 + 2]));
}

uint fetch_index(Instance instance, uint index) {
	if (instance.index_address == uvec2(0)) {
		return index;
	}
	UintData indices = UintData(instance.index_address);
	if (bool(instance.flags & INSTANCE_FLAG_INDEX_16)) {
		return (indices.v[index >> 1] >> ((index & 1) * 16)) & 0xFFFF;
	}
	return indices.v[index];
}

Hit trace_ray(vec3 origin, vec3 direction, float max_dist) {
	Hit hit;
	hit.hit = false;
	hit.back_face = false;
	hit.dist = FAR;
	hit.position = vec3(0.0);
	hit.normal = -direction;

	rayQueryEXT query;
	rayQueryInitializeEXT(query, scene, gl_RayFlagsOpaqueEXT, 0xFF, origin, 0.0, direction, max_dist);
	while (rayQueryProceedEXT(query)) {
	}
	if (rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionNoneEXT) {
		return hit;
	}

	Instance instance = instances.data[rayQueryGetIntersectionInstanceCustomIndexEXT(query, true)];
	uint first = uint(rayQueryGetIntersectionPrimitiveIndexEXT(query, true)) * 3;
	vec3 a = fetch_vertex(instance, fetch_index(instance, first));
	vec3 b = fetch_vertex(instance, fetch_index(instance, first + 1));
	vec3 c = fetch_vertex(instance, fetch_index(instance, first + 2));

	hit.hit = true;
	hit.dist = rayQueryGetIntersectionTEXT(query, true);
	hit.position = origin + direction * hit.dist;
	// Front faces are clockwise.
	hit.normal = normalize((cross(c - a, b - a) * rayQueryGetIntersectionWorldToObjectEXT(query, true)).xyz);
	bool back_face = dot(hit.normal, direction) > 0.0;
	if (back_face) {
		hit.normal = -hit.normal;
	}
	if (!bool(instance.flags & INSTANCE_FLAG_TWO_SIDED)) {
		hit.back_face = back_face != bool(instance.flags & INSTANCE_FLAG_CULL_FRONT);
	}
	return hit;
}

bool trace_shadow_ray(vec3 origin, vec3 direction, float dist) {
	rayQueryEXT query;
	rayQueryInitializeEXT(query, scene, gl_RayFlagsOpaqueEXT | gl_RayFlagsTerminateOnFirstHitEXT, 0xFF, origin, 0.0, direction, dist);
	while (rayQueryProceedEXT(query)) {
	}
	return rayQueryGetIntersectionTypeEXT(query, true) != gl_RayQueryCommittedIntersectionNoneEXT;
}

bool trace_shadow(vec3 position, vec3 normal, vec3 direction, float dist) {
	float bias = 0.001 + 0.00001 * length(position);
	return trace_shadow_ray(position + normal * bias, direction, max(dist - 0.01, 0.0));
}

bool probe_gi_visible(uint cascade, vec3 position, vec3 normal, vec3 probe_position) {
	vec3 origin = position + normal * (0.001 + 0.00001 * length(position));
	vec3 rel = probe_position - origin;
	float dist = length(rel);
	return dist < 0.001 || !trace_shadow_ray(origin, rel / dist, dist);
}

#else // Distance fields.

// How much the geometry of a voxel faces a direction. Distance fields have no sides, but the voxels know where their geometry was facing.
float voxel_facing_dot(uint facing, vec3 direction) {
	vec3 positive = mix(vec3(-1.0), direction, bvec3((uvec3(facing) >> uvec3(0, 1, 2)) & 1));
	vec3 negative = mix(vec3(-1.0), -direction, bvec3((uvec3(facing) >> uvec3(3, 4, 5)) & 1));
	vec3 best = max(positive, negative);
	return max(best.x, max(best.y, best.z));
}

Hit trace_ray(vec3 origin, vec3 direction, float max_dist) {
	Hit hit;
	uint cascade = params.cascade;
	float cell_size = probe_gi.cascades[cascade].cell_size;
	vec3 start = to_voxel(cascade, origin);

	float t = 0.0;
	bool inside = in_voxel_grid(start) && voxel_distance(cascade, start) < 0.05;
	if (inside) {
		// The probe touches a surface. Assume that it's at the visible side.
		// It's often exactly between two voxels, so look at all the ones that touch it instead of relying on rounding.
		uint facing = 0;
		for (int i = 0; i < 8; i++) {
			ivec3 voxel = ivec3(floor(start - 0.5)) + ((ivec3(i) >> ivec3(0, 1, 2)) & 1);
			if (all(greaterThanEqual(voxel, ivec3(0))) && all(lessThan(voxel, ivec3(VOXEL_GRID)))) {
				facing |= texelFetch(voxel_facing, voxel + ivec3(0, 0, int(cascade) * VOXEL_GRID), 0).r;
			}
		}
		if (facing != 0 && voxel_facing_dot(facing, direction) < 0.0) {
			t = cell_size * 0.25;
		} else {
			for (int i = 0; i < 8 && inside; i++) {
				t += cell_size * 0.5;
				vec3 voxel = start + direction * t / cell_size;
				inside = in_voxel_grid(voxel) && voxel_distance(cascade, voxel) < 0.05;
			}
			if (!inside) {
				t += march(params.cascade, origin + direction * t, direction, max_dist, cascade);
			}
		}
	} else {
		t = march(params.cascade, origin, direction, max_dist, cascade);
	}

	hit.hit = t < FAR;
	hit.back_face = false;
	hit.dist = t;
	hit.position = origin + direction * t;
	hit.normal = -direction;
	if (hit.hit) {
		vec3 voxel = to_voxel(cascade, hit.position);
		const vec2 e = vec2(0.75, 0.0);
		vec3 gradient = vec3(
				voxel_distance(cascade, voxel + e.xyy) - voxel_distance(cascade, voxel - e.xyy),
				voxel_distance(cascade, voxel + e.yxy) - voxel_distance(cascade, voxel - e.yxy),
				voxel_distance(cascade, voxel + e.yyx) - voxel_distance(cascade, voxel - e.yyx));
		if (dot(gradient, gradient) > 1e-6 && dot(gradient, direction) < 0.0) {
			hit.normal = normalize(gradient);
		}
	}
	return hit;
}

bool trace_shadow(vec3 position, vec3 normal, vec3 direction, float dist) {
	uint cascade = min(voxel_cascade(params.cascade, position), probe_gi.cascade_count - 1);
	float cell_size = probe_gi.cascades[cascade].cell_size;
	// Leave the voxels of this surface, and stop before the ones the light may be attached to.
	return march(params.cascade, position + (normal + direction * 0.5) * cell_size, direction, dist - cell_size * 2.5, cascade) < FAR;
}

bool probe_gi_visible(uint cascade, vec3 position, vec3 normal, vec3 probe_position) {
	return voxel_probe_visible(cascade, position, normal, probe_position);
}

#endif

float get_omni_attenuation(float dist, float inv_range, float decay) {
	float nd = dist * inv_range;
	nd *= nd;
	nd *= nd; // nd^4
	nd = max(1.0 - nd, 0.0);
	nd *= nd; // nd^2
	return nd * pow(max(dist, 0.0001), -decay);
}

vec3 light_surface(Light light, vec3 position, vec3 normal) {
	vec3 direction;
	float dist = FAR;
	float attenuation = 1.0;

	if (light.type == LIGHT_TYPE_DIRECTIONAL) {
		direction = -light.direction;
	} else {
		vec3 light_position = light.position;
		if (light.type == LIGHT_TYPE_AREA) {
			// One random point for each ray. The noise averages out in the probes.
			light_position += light.area_width.xyz * (rand() - 0.5) + light.area_height.xyz * (rand() - 0.5);
		}
		vec3 rel = light_position - position;
		dist = max(length(rel), 0.001);
		direction = rel / dist;

		if (light.type == LIGHT_TYPE_AREA) {
			float area = length(cross(light.area_width.xyz, light.area_height.xyz));
			attenuation = get_omni_attenuation(dist, 1.0 / light.radius, light.attenuation - 2.0);
			attenuation *= max(dot(-direction, light.direction), 0.0) * area / max(dist * dist, area * 0.001);
		} else {
			attenuation = get_omni_attenuation(dist, 1.0 / light.radius, light.attenuation);
			if (light.type == LIGHT_TYPE_SPOT) {
				float cos_angle = dot(-direction, light.direction);
				if (cos_angle < light.cos_spot_angle) {
					return vec3(0.0);
				}
				float rim = max(0.0001, (1.0 - cos_angle) / (1.0 - light.cos_spot_angle));
				attenuation *= 1.0 - pow(rim, light.inv_spot_attenuation);
			}
		}
	}

	attenuation *= max(dot(normal, direction), 0.0);
	if (attenuation < 0.00001 || (light.has_shadow && trace_shadow(position, normal, direction, dist))) {
		return vec3(0.0);
	}
	return light.color * light.energy * attenuation;
}

vec3 sky_light(vec3 direction) {
	if (params.sky_mode == SKY_MODE_COLOR) {
		return params.sky_color * params.sky_energy;
	} else if (params.sky_mode == SKY_MODE_SKY) {
		vec4 q = params.sky_orientation;
		vec3 d = direction + 2.0 * cross(q.xyz, cross(q.xyz, direction) + q.w * direction);
		vec2 uv = vec3_to_oct_with_border(d, params.sky_border_size);
#ifdef USE_RADIANCE_OCTMAP_ARRAY
		return textureLod(sampler2DArray(sky_radiance, sky_sampler), vec3(uv, 0.0), 2.0).rgb * params.sky_energy;
#else
		return textureLod(sampler2D(sky_radiance, sky_sampler), uv, 2.0).rgb * params.sky_energy;
#endif
	}
	return vec3(0.0);
}

// The light that a ray brings back. Can mark the hit as a back face.
vec3 hit_radiance(inout Hit hit, vec3 direction) {
	vec3 radiance = vec3(0.0);
	if (!hit.hit) {
		radiance = sky_light(direction);
	} else if (!hit.back_face) {
		vec3 albedo;
		vec3 emission;
		uint facing;
		fetch_material(hit.position, hit.normal, albedo, emission, facing);

#ifndef TRACE_HARDWARE
		hit.back_face = facing != 0 && voxel_facing_dot(facing, -direction) < -0.2;
#endif

		vec3 light = vec3(0.0);
		uint samples = min(params.light_count, MAX_LIGHT_SAMPLES);
		for (uint i = 0; i < samples; i++) {
			// With many lights, pick a random one out of each group.
			uint index = min(uint((float(i) + (params.light_count > samples ? rand() : 0.0)) * float(params.light_count) / float(samples)), params.light_count - 1);
			light += light_surface(lights.data[index], hit.position, hit.normal);
		}
		light *= float(params.light_count) / float(max(samples, 1));

		// The probes already contain the light of the previous bounces, so this converges to infinite bounces.
		vec3 specular;
		light += probe_gi_sample(params.cascade, hit.position, false, hit.normal, hit.normal, true, specular).rgb;

		radiance = hit.back_face ? vec3(0.0) : emission + albedo * light;
	}
	return radiance;
}
