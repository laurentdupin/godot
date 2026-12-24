// Distance field tracing for Probe GI. Needs probe_gi_inc.glsl with PROBE_GI_SAMPLE.

#define VOXEL_GRID 128
#define FAR 10000.0

// Voxelized scene. All the cascades are stacked in Z.
layout(set = 0, binding = 4) uniform texture3D voxel_sdf;

vec3 to_voxel(uint cascade, vec3 position) {
	return (position - probe_gi.cascades[cascade].origin) / probe_gi.cascades[cascade].cell_size;
}

bool in_voxel_grid(vec3 voxel) {
	return all(greaterThanEqual(voxel, vec3(0.0))) && all(lessThan(voxel, vec3(VOXEL_GRID)));
}

// Distance to the closest solid voxel, in voxels.
float voxel_distance(uint cascade, vec3 voxel) {
	voxel = clamp(voxel, vec3(0.5), vec3(VOXEL_GRID - 0.5));
	voxel.z += float(cascade * VOXEL_GRID);
	return textureLod(sampler3D(voxel_sdf, probe_gi_sampler), voxel / vec3(VOXEL_GRID, VOXEL_GRID, VOXEL_GRID * probe_gi.cascade_count), 0.0).r * 255.0 - 1.0;
}

// First cascade that contains this position, starting from another one.
uint voxel_cascade(uint first_cascade, vec3 position) {
	for (uint i = first_cascade; i < probe_gi.cascade_count; i++) {
		if (in_voxel_grid(to_voxel(i, position))) {
			return i;
		}
	}
	return probe_gi.cascade_count;
}

// Returns the distance to the first solid voxel, or FAR.
float march(uint cascade, vec3 origin, vec3 direction, float max_dist, out uint hit_cascade) {
	float t = 0.0;
	hit_cascade = 0;
	for (int i = 0; i < 192; i++) {
		if (t >= max_dist) {
			return FAR;
		}
		vec3 voxel = to_voxel(cascade, origin + direction * t);
		if (!in_voxel_grid(voxel)) {
			cascade++;
			if (cascade == probe_gi.cascade_count) {
				return FAR;
			}
			continue;
		}
		float d = voxel_distance(cascade, voxel);
		if (d < 0.05) {
			hit_cascade = cascade;
			return t;
		}
		t += max(d, 0.1) * probe_gi.cascades[cascade].cell_size;
	}
	return FAR;
}

// If a probe can be reached from a surface without going through solid voxels.
bool voxel_probe_visible(uint first_cascade, vec3 position, vec3 normal, vec3 probe_position) {
	uint cascade = min(voxel_cascade(first_cascade, position), probe_gi.cascade_count - 1);
	float cell_size = probe_gi.cascades[cascade].cell_size;
	vec3 rel = probe_position - position;
	float dist = length(rel);
	vec3 direction = rel / max(dist, 1e-5);
	if (dot(direction, normal) < 0.05) {
		return false; // At the other side of the surface, which can be too close to it for the voxels to tell.
	}
	// Leave the voxels of this surface, and stop before the ones the probe may be touching.
	return march(cascade, position + (normal + direction * 0.5) * cell_size, direction, dist - cell_size * 1.5, cascade) >= FAR;
}
