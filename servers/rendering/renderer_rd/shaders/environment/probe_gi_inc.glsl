// Data and functions shared by every Probe GI pass.
//
// Each cascade is a cube of PROBE_AXIS^3 probes. Probes keep their texels while the
// cascade scrolls (toroidal addressing), so no history needs to be copied.

#define PROBE_GI_MAX_CASCADES 8

struct ProbeGICascade {
	vec3 origin; // World position of the first probe.
	float spacing; // Distance between probes.
	ivec3 base; // World index of the first probe.
	float cell_size; // Size of a voxel.
	ivec3 prev_base; // Same as base, when this cascade was last updated.
	uint reset; // All the previous data is invalid.
	vec3 origin_from_camera;
	float pad;
};

layout(set = 0, binding = 0, std140) uniform ProbeGIData {
	ProbeGICascade cascades[PROBE_GI_MAX_CASCADES];
	uint cascade_count;
	float energy;
	float normal_bias; // In probe spacings.
	uint pad;
}
probe_gi;

vec2 probe_gi_oct_wrap(vec2 v) {
	return (1.0 - abs(v.yx)) * vec2(v.x >= 0.0 ? 1.0 : -1.0, v.y >= 0.0 ? 1.0 : -1.0);
}

vec2 probe_gi_oct_encode(vec3 n) {
	n /= (abs(n.x) + abs(n.y) + abs(n.z));
	n.xy = n.z >= 0.0 ? n.xy : probe_gi_oct_wrap(n.xy);
	return n.xy * 0.5 + 0.5;
}

vec3 probe_gi_oct_decode(vec2 f) {
	f = f * 2.0 - 1.0;
	vec3 n = vec3(f, 1.0 - abs(f.x) - abs(f.y));
	if (n.z < 0.0) {
		n.xy = probe_gi_oct_wrap(n.xy);
	}
	return normalize(n);
}

// Top left texel of a probe in the atlas, including its border. World index in, so it doesn't change when scrolling.
// The remainder is undefined for negative numbers, so shift them by a large multiple first.
ivec3 probe_gi_wrap(ivec3 index) {
	return ivec3(uvec3(index + (PROBE_AXIS << 24)) % uint(PROBE_AXIS));
}

ivec2 probe_gi_tile(ivec3 world_index) {
	ivec3 slot = probe_gi_wrap(world_index);
	return ivec2(slot.x + slot.z * PROBE_AXIS, slot.y);
}

// Local index of the probe that uses a tile.
ivec3 probe_gi_tile_probe(ivec2 tile, ivec3 base) {
	return probe_gi_wrap(ivec3(tile.x % PROBE_AXIS, tile.y, tile.x / PROBE_AXIS) - base);
}

// If the probe entered the cascade since the last update, its tile contains data from another place.
bool probe_gi_is_new(uint cascade, ivec3 local) {
	ivec3 prev_local = probe_gi.cascades[cascade].base + local - probe_gi.cascades[cascade].prev_base;
	return probe_gi.cascades[cascade].reset != 0 || any(lessThan(prev_local, ivec3(0))) || any(greaterThanEqual(prev_local, ivec3(PROBE_AXIS)));
}

// Evenly distributed directions, rotated differently each frame.
vec3 probe_gi_ray_direction(uint index, uint count, vec4 rotation) {
	float phi = 6.28318530718 * fract(float(index) * 0.61803398875);
	float z = 1.0 - (2.0 * float(index) + 1.0) / float(count);
	float r = sqrt(clamp(1.0 - z * z, 0.0, 1.0));
	vec3 d = vec3(cos(phi) * r, sin(phi) * r, z);
	return normalize(d + 2.0 * cross(rotation.xyz, cross(rotation.xyz, d) + rotation.w * d));
}

#ifdef PROBE_GI_SAMPLE

layout(set = 0, binding = 1) uniform sampler probe_gi_sampler;
layout(set = 0, binding = 2) uniform texture2DArray probe_gi_irradiance; // RGB is irradiance / PI. A is the amount of accumulated frames, 0 if the probe is unusable.
layout(set = 0, binding = 3) uniform texture2DArray probe_gi_distance; // Mean distance and mean squared distance.
layout(set = 0, binding = 13) uniform texture2DArray probe_gi_offsets; // XYZ is how far the probe was moved out of geometry, in spacings.

#ifdef PROBE_GI_RADIANCE
layout(set = 0, binding = 21) uniform texture2DArray probe_gi_radiance; // RGB is the light that arrives from each direction. A is 0 if it's not known yet.
vec3 probe_gi_direction; // Set it before calling probe_gi_sample().
vec3 probe_gi_estimate; // The irradiance / PI for the normal, premultiplied by alpha. Set by probe_gi_sample().
#endif

vec4 probe_gi_fetch(texture2DArray tex, ivec2 tile, int oct_size, vec3 direction, uint cascade) {
	vec2 texel = vec2(tile * (oct_size + 2) + 1) + probe_gi_oct_encode(direction) * float(oct_size);
	return textureLod(sampler2DArray(tex, probe_gi_sampler), vec3(texel / vec2((oct_size + 2) * ivec2(PROBE_AXIS * PROBE_AXIS, PROBE_AXIS)), float(cascade)), 0.0);
}

#ifdef PROBE_GI_VISIBILITY
// Implemented by each pass. World positions.
bool probe_gi_visible(uint cascade, vec3 position, vec3 normal, vec3 probe_position);
#ifdef PROBE_GI_VISIBILITY_RANDOM
float rand();
#endif
#endif

// Position is relative to the cascade origin. The returned alpha is 0 if no usable probe was found.
// The specular direction is only used with PROBE_GI_SPECULAR.
//
// With PROBE_GI_VISIBILITY only the probes that can be seen from the position are used, so no light leaks through walls.
// With PROBE_GI_VISIBILITY_EXACT that test is trusted. Otherwise the distances stored in the probes are used as well.
// If no probe is visible, the fallback is an estimate from the distances stored in the probes (which is all there is without it).
// Without test_visibility only the estimate is used.
//
// With PROBE_GI_RADIANCE the result is the light that arrives from probe_gi_direction instead, unless it's an estimate.
// Its average over many random directions around the normal is the same. The specular light is always an estimate.
vec4 probe_gi_sample_cascade(uint cascade, vec3 position, vec3 normal, vec3 specular_direction, bool test_visibility, inout vec3 specular, out vec4 fallback) {
	vec3 total_specular = vec3(0.0);
	float spacing = probe_gi.cascades[cascade].spacing;
	vec3 grid = position / spacing;
	ivec3 base = clamp(ivec3(floor(grid)), ivec3(0), ivec3(PROBE_AXIS - 2));
	vec3 alpha = clamp(grid - vec3(base), vec3(0.0), vec3(1.0));
	vec3 biased = position + normal * probe_gi.normal_bias * spacing;

#ifdef PROBE_GI_VISIBILITY_RANDOM
	float weights[8];
	vec3 colors[8];
	vec3 positions[8];
#ifdef PROBE_GI_RADIANCE
	ivec2 tiles[8];
#endif
	float weight_sum = 0.0;
#endif

	vec4 total = vec4(0.0);
	fallback = vec4(0.0);
	for (int i = 0; i < 8; i++) {
		ivec3 offset = (ivec3(i) >> ivec3(0, 1, 2)) & 1;
		ivec3 probe = base + offset;
		ivec2 tile = probe_gi_tile(probe_gi.cascades[cascade].base + probe);
#ifdef PROBE_GI_VISIBILITY_RANDOM
		weights[i] = 0.0;
#endif

		vec4 irradiance = probe_gi_fetch(probe_gi_irradiance, tile, IRRADIANCE_OCT_SIZE, normal, cascade);
		if (irradiance.a < 0.5) {
			continue; // Inside of geometry, or not traced yet.
		}
		vec3 probe_position = (vec3(probe) + texelFetch(sampler2DArray(probe_gi_offsets, probe_gi_sampler), ivec3(tile, int(cascade)), 0).xyz) * spacing;

		// Probes behind the surface matter less, but don't cut them off or the result becomes unstable.
		vec3 to_probe = probe_position - position;
		float wrap = dot(to_probe / max(length(to_probe), 1e-5), normal) * 0.5 + 0.5;
		float weight = wrap * wrap + 0.2;
		vec3 trilinear = mix(1.0 - alpha, alpha, vec3(offset));
		float interpolation = max(trilinear.x * trilinear.y * trilinear.z, 1e-4);

#ifdef PROBE_GI_VISIBILITY
		// Leave out the probes that barely matter, each one has a cost. There is always one with at least 1/8.
		float visible_weight = weight * max(interpolation - 0.02, 0.0);
#endif

		// Chebyshev visibility test, so light doesn't leak through walls.
		vec3 from_probe = biased - probe_position;
		float dist = length(from_probe);
		vec2 moments = probe_gi_fetch(probe_gi_distance, tile, DISTANCE_OCT_SIZE, from_probe / max(dist, 1e-5), cascade).rg;
		if (dist > moments.x) {
			float variance = abs(moments.y - moments.x * moments.x);
			float d = dist - moments.x;
			float visibility = variance / max(variance + d * d, 1e-8);
			weight *= visibility * visibility * visibility;
		}

		// Crush tiny weights, they are mostly leaks.
		weight = max(weight, 1e-6);
		if (weight < 0.2) {
			weight *= weight * weight * (1.0 / (0.2 * 0.2));
		}
		weight *= interpolation;

#ifdef PROBE_GI_VISIBILITY
		fallback += vec4(irradiance.rgb, 1.0) * weight;
#if defined(PROBE_GI_RADIANCE) && defined(PROBE_GI_SPECULAR)
		total_specular += probe_gi_fetch(probe_gi_irradiance, tile, IRRADIANCE_OCT_SIZE, specular_direction, cascade).rgb * weight;
#endif
		if (!test_visibility) {
#if defined(PROBE_GI_SPECULAR) && !defined(PROBE_GI_RADIANCE)
			total_specular += probe_gi_fetch(probe_gi_irradiance, tile, IRRADIANCE_OCT_SIZE, specular_direction, cascade).rgb * weight;
#endif
			continue;
		}
#ifdef PROBE_GI_VISIBILITY_RANDOM
#ifndef PROBE_GI_VISIBILITY_EXACT
		visible_weight = weight;
#endif
		weights[i] = visible_weight;
		colors[i] = irradiance.rgb;
		positions[i] = probe_position;
#ifdef PROBE_GI_RADIANCE
		tiles[i] = tile;
#endif
		weight_sum += visible_weight;
		continue;
#else
		if (visible_weight <= 0.0 || !probe_gi_visible(cascade, position + probe_gi.cascades[cascade].origin, normal, probe_position + probe_gi.cascades[cascade].origin)) {
			continue;
		}
#ifdef PROBE_GI_VISIBILITY_EXACT
		weight = visible_weight;
#endif
#endif
#endif // PROBE_GI_VISIBILITY

		total += vec4(irradiance.rgb, 1.0) * weight;
#ifdef PROBE_GI_SPECULAR
		total_specular += probe_gi_fetch(probe_gi_irradiance, tile, IRRADIANCE_OCT_SIZE, specular_direction, cascade).rgb * weight;
#endif
	}

#ifdef PROBE_GI_VISIBILITY
	if (!test_visibility) {
		total = fallback;
	}
#endif

#ifdef PROBE_GI_VISIBILITY_RANDOM
	// Pick random probes until one is visible. This has the same average as testing all of them, but the first one is usually enough.
	for (int i = 0; i < 8 && weight_sum > 1e-6; i++) {
		float pick = rand() * weight_sum;
		int chosen = -1;
		for (int j = 0; j < 8; j++) {
			if (weights[j] > 0.0) {
				chosen = j;
				pick -= weights[j];
				if (pick <= 0.0) {
					break;
				}
			}
		}
		if (chosen < 0) {
			break;
		}
		if (probe_gi_visible(cascade, position + probe_gi.cascades[cascade].origin, normal, positions[chosen] + probe_gi.cascades[cascade].origin)) {
			total = vec4(colors[chosen], 1.0);
#ifdef PROBE_GI_RADIANCE
			vec4 radiance = probe_gi_fetch(probe_gi_radiance, tiles[chosen], RADIANCE_OCT_SIZE, probe_gi_direction, cascade);
			if (radiance.a > 0.0) {
				total.rgb = radiance.rgb;
			}
#endif
			break;
		}
		weight_sum -= weights[chosen];
		weights[chosen] = 0.0;
	}
#endif

#ifdef PROBE_GI_RADIANCE
	specular = total_specular / max(fallback.a, 1e-20);
#else
	specular = total_specular / max(total.a, 1e-20);
#endif
	fallback = fallback.a > 0.0 ? vec4(fallback.rgb / fallback.a, 1.0) : vec4(0.0);
	return total.a > 0.0 ? vec4(total.rgb / total.a, 1.0) : vec4(0.0);
}

// How much of the result should come from this cascade. Fades over the outermost probes.
float probe_gi_cascade_weight(vec3 position, float spacing) {
	vec3 border = min(position, vec3(float(PROBE_AXIS - 1) * spacing) - position) / spacing;
	return clamp(min(border.x, min(border.y, border.z)), 0.0, 1.0);
}

// Returns the irradiance / PI, premultiplied by alpha.
vec4 probe_gi_sample(uint first_cascade, vec3 position, bool from_camera, vec3 normal, vec3 specular_direction, bool test_visibility, out vec3 specular) {
	vec4 result = vec4(0.0);
	specular = vec3(0.0);
	vec4 fallback = vec4(0.0);
#ifdef PROBE_GI_RADIANCE
	probe_gi_estimate = vec3(0.0);
#endif
	for (uint i = first_cascade; i < probe_gi.cascade_count && result.a < 0.999; i++) {
		vec3 local = position - (from_camera ? probe_gi.cascades[i].origin_from_camera : probe_gi.cascades[i].origin);
		float weight = probe_gi_cascade_weight(local, probe_gi.cascades[i].spacing);
		if (weight > 0.0) {
			vec3 cascade_specular;
			weight *= 1.0 - result.a;
			vec4 cascade_fallback;
			result += probe_gi_sample_cascade(i, local, normal, specular_direction, test_visibility, cascade_specular, cascade_fallback) * weight;
			specular += cascade_specular * weight;
			fallback += cascade_fallback * (1.0 - fallback.a);
#ifdef PROBE_GI_RADIANCE
			probe_gi_estimate += cascade_fallback.rgb * weight;
#endif
		}
	}
#ifdef PROBE_GI_VISIBILITY
	// No visible probe at any scale, like in a narrow gap.
	fallback *= 1.0 - result.a;
	result += fallback;
#ifndef PROBE_GI_RADIANCE
	specular += fallback.rgb;
#endif
#endif
	return result;
}

#endif // PROBE_GI_SAMPLE
