/**************************************************************************/
/*  probe_gi.cpp                                                          */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "probe_gi.h"

#include "servers/rendering/renderer_rd/renderer_scene_render_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/light_storage.h"
#include "servers/rendering/renderer_rd/storage_rd/material_storage.h"
#include "servers/rendering/renderer_rd/storage_rd/mesh_storage.h"
#include "servers/rendering/renderer_rd/storage_rd/texture_storage.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"
#include "servers/rendering/rendering_server_default.h"
#include "servers/rendering/rendering_server_globals.h"

using namespace RendererRD;

void ProbeGI::Buffers::free_data() {
}

void ProbeGI::Buffers::History::free() {
	for (int i = 0; i < 2; i++) {
		for (RID *rid : { &color[i], &moments[i], &surface[i] }) {
			if (rid->is_valid()) {
				RD::get_singleton()->free_rid(*rid);
				*rid = RID();
			}
		}
	}
	correction.free();
	size = Size2i();
	valid = false;
}

void ProbeGI::Buffers::History::Correction::free() {
	for (int i = 0; i < 2; i++) {
		for (RID *rid : { &exact_light[i], &rough_light[i], &surface[i], &filtered_exact_light[i], &filtered_rough_light[i] }) {
			if (rid->is_valid()) {
				RD::get_singleton()->free_rid(*rid);
				*rid = RID();
			}
		}
	}
	size = Size2i();
}

void ProbeGI::Buffers::Reference::free() {
	if (accumulated.is_valid()) {
		RD::get_singleton()->free_rid(accumulated);
		accumulated = RID();
	}
	size = Size2i();
	frames = 0;
}

ProbeGI::Buffers::~Buffers() {
	for (History &view_history : history) {
		view_history.free();
	}
	for (Reference &view_reference : references) {
		view_reference.free();
	}
	if (materials_set.is_valid() && RD::get_singleton()->uniform_set_is_valid(materials_set)) {
		RD::get_singleton()->free_rid(materials_set);
	}
	RID rids[] = { voxel_sdf, voxel_albedo, voxel_emission, voxel_emission_aniso, voxel_facing, irradiance, distance, radiance, offsets, data_ubo, lights_buffer, shadow_maps_ubo, rays_buffer, tlas, instances_buffer };
	for (const RID &rid : rids) {
		if (rid.is_valid()) {
			RD::get_singleton()->free_rid(rid);
		}
	}
}

bool ProbeGI::uses_hardware(RSE::EnvironmentProbeGITracing p_tracing) const {
	switch (p_tracing) {
		case RSE::ENV_PROBE_GI_TRACING_COMPUTE:
			return false;
		case RSE::ENV_PROBE_GI_TRACING_HARDWARE:
		case RSE::ENV_PROBE_GI_TRACING_REFERENCE:
			if (!hardware_supported) {
				WARN_PRINT_ONCE("Hardware ray tracing is not supported by this GPU or driver. Probe GI will use compute shaders instead.");
			}
			return hardware_supported;
		default:
			// More accurate and at least as fast, both on dedicated and integrated GPUs.
			return hardware_supported;
	}
}

Ref<ProbeGI::Buffers> ProbeGI::create_buffers(uint32_t p_cascade_count) {
	Ref<Buffers> buffers;
	buffers.instantiate();
	buffers->probe_gi = this;
	buffers->cascade_count = MIN(p_cascade_count, (uint32_t)MAX_CASCADES);

	auto create_texture = [](const RD::TextureFormat &p_format, const String &p_name) {
		RID texture = RD::get_singleton()->texture_create(p_format, RD::TextureView());
		RD::get_singleton()->set_resource_name(texture, p_name);
		RD::get_singleton()->texture_clear(texture, Color(0, 0, 0, 0), 0, 1, 0, p_format.array_layers);
		return texture;
	};

	RD::TextureFormat tf;
	tf.texture_type = RD::TEXTURE_TYPE_3D;
	tf.width = GI::SDFGI::CASCADE_SIZE;
	tf.height = GI::SDFGI::CASCADE_SIZE;
	tf.depth = GI::SDFGI::CASCADE_SIZE * buffers->cascade_count;
	tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
	tf.format = RD::DATA_FORMAT_R8_UNORM;
	buffers->voxel_sdf = create_texture(tf, "Probe GI Voxel SDF");
	tf.format = RD::DATA_FORMAT_R16_UINT;
	buffers->voxel_albedo = create_texture(tf, "Probe GI Voxel Albedo");
	tf.format = RD::DATA_FORMAT_R32_UINT;
	buffers->voxel_emission = create_texture(tf, "Probe GI Voxel Emission");
	buffers->voxel_emission_aniso = create_texture(tf, "Probe GI Voxel Emission Aniso");
	buffers->voxel_facing = create_texture(tf, "Probe GI Voxel Facing");

	tf = RD::TextureFormat();
	tf.texture_type = RD::TEXTURE_TYPE_2D_ARRAY;
	tf.array_layers = buffers->cascade_count;
	tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
	tf.width = PROBE_AXIS * PROBE_AXIS * (IRRADIANCE_OCT_SIZE + 2);
	tf.height = PROBE_AXIS * (IRRADIANCE_OCT_SIZE + 2);
	tf.format = RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
	buffers->irradiance = create_texture(tf, "Probe GI Irradiance");
	tf.width = PROBE_AXIS * PROBE_AXIS * (DISTANCE_OCT_SIZE + 2);
	tf.height = PROBE_AXIS * (DISTANCE_OCT_SIZE + 2);
	tf.format = RD::DATA_FORMAT_R16G16_SFLOAT;
	buffers->distance = create_texture(tf, "Probe GI Distance");
	tf.width = PROBE_AXIS * PROBE_AXIS;
	tf.height = PROBE_AXIS;
	tf.format = RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
	buffers->offsets = create_texture(tf, "Probe GI Offsets");

	buffers->data_ubo = RD::get_singleton()->uniform_buffer_create(sizeof(DataUBO));
	buffers->shadow_maps_ubo = RD::get_singleton()->uniform_buffer_create(sizeof(ShadowMapsUBO));
	buffers->lights_buffer = RD::get_singleton()->storage_buffer_create(sizeof(Light) * MAX_LIGHTS);

	return buffers;
}

void ProbeGI::store_cascade(Ref<Buffers> p_buffers, Ref<GI::SDFGI> p_sdfgi, uint32_t p_cascade) {
	ERR_FAIL_COND(p_buffers.is_null() || p_sdfgi.is_null());
	ERR_FAIL_UNSIGNED_INDEX(p_cascade, p_buffers->cascade_count);

	const Vector3 size = Vector3(1, 1, 1) * GI::SDFGI::CASCADE_SIZE;
	const Vector3 to = Vector3(0, 0, p_cascade * GI::SDFGI::CASCADE_SIZE);
	RD::get_singleton()->texture_copy(p_sdfgi->cascades[p_cascade].sdf_tex, p_buffers->voxel_sdf, Vector3(), to, size, 0, 0, 0, 0);
	RD::get_singleton()->texture_copy(p_sdfgi->render_albedo, p_buffers->voxel_albedo, Vector3(), to, size, 0, 0, 0, 0);
	RD::get_singleton()->texture_copy(p_sdfgi->render_emission, p_buffers->voxel_emission, Vector3(), to, size, 0, 0, 0, 0);
	RD::get_singleton()->texture_copy(p_sdfgi->render_emission_aniso, p_buffers->voxel_emission_aniso, Vector3(), to, size, 0, 0, 0, 0);
	RD::get_singleton()->texture_copy(p_sdfgi->render_geom_facing, p_buffers->voxel_facing, Vector3(), to, size, 0, 0, 0, 0);
}

uint32_t ProbeGI::_update_lights(Buffers *p_buffers, const RenderDataRD *p_render_data) {
	if (p_render_data->sdfgi_update_data == nullptr) {
		return 0;
	}

	LightStorage *light_storage = LightStorage::get_singleton();
	const bool physical_units = RendererSceneRenderRD::get_singleton()->is_using_physical_light_units();
	float exposure_normalization = 1.0;
	if (p_render_data->camera_attributes.is_valid()) {
		exposure_normalization = RSG::camera_attributes->camera_attributes_get_exposure_normalization_factor(p_render_data->camera_attributes);
	}

	thread_local LocalVector<Light> lights;
	lights.clear();
	p_buffers->shadow_map_lights.clear();

	auto add_light = [&](RID p_light_instance) {
		if (lights.size() == MAX_LIGHTS) {
			WARN_PRINT_ONCE(vformat("Probe GI supports up to %d lights. The other lights will only provide direct lighting.", (int)MAX_LIGHTS));
			return;
		}
		ERR_FAIL_COND(!light_storage->owns_light_instance(p_light_instance));

		const RID base = light_storage->light_instance_get_base_light(p_light_instance);
		const Transform3D transform = light_storage->light_instance_get_base_transform(p_light_instance);
		const RSE::LightType type = light_storage->light_get_type(base);

		if (type == RSE::LIGHT_DIRECTIONAL && light_storage->light_directional_get_sky_mode(base) == RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY) {
			return;
		}

		Light light;
		memset(&light, 0, sizeof(Light));

		const Vector3 direction = -transform.basis.get_column(Vector3::AXIS_Z).normalized();
		const Color color = light_storage->light_get_color(base).srgb_to_linear();
		for (int i = 0; i < 3; i++) {
			light.direction[i] = direction[i];
			light.position[i] = transform.origin[i];
			light.color[i] = color[i];
		}
		light.type = type;
		light.has_shadow = light_storage->light_has_shadow(base);

		light.energy = light_storage->light_get_param(base, RSE::LIGHT_PARAM_ENERGY) * light_storage->light_get_param(base, RSE::LIGHT_PARAM_INDIRECT_ENERGY) * exposure_normalization;
		if (physical_units) {
			light.energy *= light_storage->light_get_param(base, RSE::LIGHT_PARAM_INTENSITY);
			// Convert from luminous power to luminous intensity, same as for direct lighting.
			if (type == RSE::LIGHT_OMNI) {
				light.energy *= 1.0 / (Math::PI * 4.0);
			} else if (type == RSE::LIGHT_SPOT) {
				light.energy *= 1.0 / Math::PI;
			}
		}

		if (type != RSE::LIGHT_DIRECTIONAL) {
			light.attenuation = light_storage->light_get_param(base, RSE::LIGHT_PARAM_ATTENUATION);
			light.radius = MAX(0.001f, light_storage->light_get_param(base, RSE::LIGHT_PARAM_RANGE));
			light.size = light_storage->light_get_param(base, RSE::LIGHT_PARAM_SIZE);
		} else {
			// The parameter is the angular diameter.
			light.size = Math::tan(Math::deg_to_rad(light_storage->light_get_param(base, RSE::LIGHT_PARAM_SIZE) * 0.5));
		}
		if (type == RSE::LIGHT_SPOT) {
			light.cos_spot_angle = Math::cos(Math::deg_to_rad(light_storage->light_get_param(base, RSE::LIGHT_PARAM_SPOT_ANGLE)));
			light.inv_spot_attenuation = 1.0f / light_storage->light_get_param(base, RSE::LIGHT_PARAM_SPOT_ATTENUATION);
		} else if (type == RSE::LIGHT_AREA) {
			const Vector2 area_size = light_storage->light_area_get_size(base);
			const float area = area_size.x * area_size.y;
			if (area <= 0.0) {
				return;
			}
			const Vector3 width = transform.basis.get_column(0).normalized() * area_size.x;
			const Vector3 height = transform.basis.get_column(1).normalized() * area_size.y;
			for (int i = 0; i < 3; i++) {
				light.area_width[i] = width[i];
				light.area_height[i] = height[i];
			}
			if (light_storage->light_area_get_normalize_energy(base)) {
				light.energy /= area;
			}
		}

		light.shadow_map = -1;
		if (light.energy != 0.0) {
			if (type == RSE::LIGHT_DIRECTIONAL && light.has_shadow && p_buffers->shadow_map_lights.size() < MAX_SHADOW_MAPS) {
				light.shadow_map = p_buffers->shadow_map_lights.size();
				p_buffers->shadow_map_lights.push_back(p_light_instance);
			}
			lights.push_back(light);
		}
	};

	if (p_render_data->sdfgi_update_data->directional_lights) {
		for (const RID &light_instance : *p_render_data->sdfgi_update_data->directional_lights) {
			add_light(light_instance);
		}
	}
	if (p_render_data->sdfgi_update_data->probe_gi_lights) {
		for (const RID &light_instance : *p_render_data->sdfgi_update_data->probe_gi_lights) {
			add_light(light_instance);
		}
	}

	p_buffers->lights_hash = hash_murmur3_buffer(lights.ptr(), lights.size() * sizeof(Light));
	if (lights.size() > 0) {
		RD::get_singleton()->buffer_update(p_buffers->lights_buffer, 0, lights.size() * sizeof(Light), lights.ptr());
	}
	return lights.size();
}

RID ProbeGI::_update_shadow_maps(Buffers *p_buffers, const RenderDataRD *p_render_data) {
	LightStorage *light_storage = LightStorage::get_singleton();
	const RID shadow_atlas = light_storage->directional_shadow_get_texture();

	ShadowMapsUBO shadow_maps = {};
	const Transform3D to_view = p_render_data->scene_data->cam_transform.affine_inverse();
	MaterialStorage::store_camera(p_render_data->scene_data->cam_projection * Projection(to_view), shadow_maps.view_projection);
	for (int i = 0; i < 3; i++) {
		shadow_maps.view_depth[i] = -to_view.basis.rows[2][i]; // Forward is -Z.
	}
	shadow_maps.view_depth[3] = -to_view.origin.z;
	for (uint32_t i = 0; i < p_buffers->shadow_map_lights.size() && shadow_atlas.is_valid(); i++) {
		const RID light_instance = p_buffers->shadow_map_lights[i];
		if (!light_storage->owns_light_instance(light_instance) || light_storage->light_instance_get_shadow_pass(light_instance) != RendererSceneRenderRD::get_singleton()->get_scene_pass()) {
			continue; // Not drawn in this frame.
		}
		const RSE::LightDirectionalShadowMode mode = light_storage->light_directional_get_shadow_mode(light_storage->light_instance_get_base_light(light_instance));
		const int split_count = mode == RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL ? 1 : (mode == RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS ? 2 : 4);
		for (int j = 0; j < split_count; j++) {
			// Same as in LightStorage::update_light_buffers(), but from world space.
			Projection depth_correction;
			depth_correction.set_depth_correction(false, true, false);
			Projection bias;
			bias.set_light_bias();
			Projection atlas_rect;
			atlas_rect.set_light_atlas_rect(light_storage->light_instance_get_directional_shadow_atlas_rect(light_instance, j));
			const Projection matrix = atlas_rect * bias * depth_correction * light_storage->light_instance_get_shadow_camera(light_instance, j) * Projection(light_storage->light_instance_get_shadow_transform(light_instance, j).affine_inverse());
			MaterialStorage::store_camera(matrix, shadow_maps.matrices[i * 4 + j]);
			shadow_maps.splits[i][j] = light_storage->light_instance_get_directional_shadow_split(light_instance, j);
		}
	}
	RD::get_singleton()->buffer_update(p_buffers->shadow_maps_ubo, 0, sizeof(ShadowMapsUBO), &shadow_maps);
	return shadow_atlas.is_valid() ? shadow_atlas : TextureStorage::get_singleton()->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
}

void ProbeGI::_update_scene(Buffers *p_buffers, const LocalVector<Surface> &p_surfaces, float p_exposure_normalization) {
	MeshStorage *mesh_storage = MeshStorage::get_singleton();
	MaterialStorage *material_storage = MaterialStorage::get_singleton();

	// Many surfaces share the same material.
	thread_local HashMap<RID, InstanceData> materials;
	thread_local HashMap<RID, uint32_t> texture_indices;
	thread_local LocalVector<RID> textures;
	uint64_t content_hash = hash_murmur3_one_64(0); // What the hash below doesn't include, as it doesn't need new acceleration structures.
	materials.clear();
	texture_indices.clear();
	textures.clear();

	auto get_texture_index = [&](RID p_texture, uint32_t &r_index) {
		r_index = UINT32_MAX;
		if (p_texture.is_null()) {
			return true;
		}
		HashMap<RID, uint32_t>::Iterator E = texture_indices.find(p_texture);
		if (!E) {
			if (textures.size() == MAX_MATERIAL_TEXTURES) {
				return false;
			}
			E = texture_indices.insert(p_texture, textures.size());
			textures.push_back(p_texture);
		}
		r_index = E->value;
		return true;
	};

	auto get_material = [&](RID p_material) -> const InstanceData & {
		HashMap<RID, InstanceData>::Iterator E = materials.find(p_material);
		if (E) {
			return E->value;
		}
		InstanceData data = {};
		MaterialStorage::RayTracingMaterial material;
		if (material_storage->material_get_ray_tracing_data(p_material, material) && get_texture_index(material.albedo_texture, data.albedo_texture) && get_texture_index(material.emission_texture, data.emission_texture)) {
			typedef MaterialStorage::RayTracingMaterial Data;
			content_hash = hash_murmur3_one_64(material.albedo_texture.get_id(), content_hash);
			content_hash = hash_murmur3_one_64(material.albedo_texture_version, content_hash);
			content_hash = hash_murmur3_one_64(material.emission_texture.get_id(), content_hash);
			content_hash = hash_murmur3_one_64(material.emission_texture_version, content_hash);
			data.flags = Surface::FLAG_MATERIAL;
			data.flags |= (material.flags & Data::FLAG_VERTEX_COLOR) ? Surface::FLAG_VERTEX_COLOR : 0;
			data.flags |= (material.flags & Data::FLAG_VERTEX_COLOR_SRGB) ? Surface::FLAG_VERTEX_COLOR_SRGB : 0;
			data.flags |= (material.flags & Data::FLAG_EMISSION_ADD) ? Surface::FLAG_EMISSION_ADD : 0;
			if (material.emission_texture.is_null() && !(material.flags & Data::FLAG_EMISSION_ADD)) {
				material.emission = Color(0, 0, 0); // It's multiplied with the default texture, which is black.
			}
			data.emission_energy = material.emission_energy * p_exposure_normalization;
			for (int i = 0; i < 3; i++) {
				data.albedo[i] = material.albedo[i];
				data.emission[i] = material.emission[i] * p_exposure_normalization;
			}
			for (int i = 0; i < 2; i++) {
				data.uv_scale[i] = material.uv_scale[i];
				data.uv_offset[i] = material.uv_offset[i];
			}
			// Same as what is stored in the voxels, see scene_forward_clustered.glsl.
			const float f0 = 0.16f * material.specular * material.specular;
			const float smoothness = 1.0f - material.roughness;
			data.layer_reflectance = (f0 * (1.0f - 0.5f * material.roughness) + MIN(50.0f * f0, 1.0f) * 0.055f * smoothness * smoothness) * (1.0f - material.metallic);
		}
		return materials.insert(p_material, data)->value;
	};

	thread_local LocalVector<RD::AccelerationStructureInstance> instances;
	thread_local LocalVector<InstanceData> instances_data;
	instances.clear();
	instances_data.clear();
	uint64_t hash = hash_murmur3_one_64(p_surfaces.size());

	for (const Surface &surface : p_surfaces) {
		MeshStorage::RayTracingSurface rt_surface;
		if (!mesh_storage->mesh_surface_get_ray_tracing_data(surface.mesh_surface, rt_surface)) {
			continue; // Not made of triangles.
		}

		RD::AccelerationStructureInstance instance;
		instance.transform = surface.transform * rt_surface.transform;
		instance.id = instances.size();
		instance.flags = RD::ACCELERATION_STRUCTURE_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT;
		instance.blas = rt_surface.blas;

		InstanceData data = get_material(surface.material);
		data.vertex_address = rt_surface.vertex_address;
		data.index_address = rt_surface.index_address;
		data.attribute_address = rt_surface.attribute_address;
		data.attribute_stride = (rt_surface.attribute_stride / sizeof(uint32_t)) | ((rt_surface.uv_offset / sizeof(uint32_t)) << 16);
		data.uv_decompress[0] = rt_surface.uv_scale.x;
		data.uv_decompress[1] = rt_surface.uv_scale.y;
		if (!rt_surface.has_color) {
			data.flags &= ~Surface::FLAG_VERTEX_COLOR;
		}
		if (!rt_surface.has_uv && (data.albedo_texture != UINT32_MAX || data.emission_texture != UINT32_MAX)) {
			data.albedo_texture = data.emission_texture = UINT32_MAX;
			data.flags &= ~Surface::FLAG_MATERIAL;
		}
		data.flags |= surface.flags;
		if (rt_surface.compressed) {
			data.flags |= Surface::FLAG_COMPRESSED;
		}
		if (rt_surface.index_16) {
			data.flags |= Surface::FLAG_INDEX_16;
		}

		content_hash = hash_murmur3_one_64(rt_surface.attribute_version, content_hash);
		hash = hash_murmur3_one_64(instance.blas.get_id(), hash);
		hash = hash_murmur3_one_64(hash_murmur3_buffer(&data, sizeof(InstanceData)), hash);
		hash = hash_murmur3_one_64(HashMapHasherDefault::hash(instance.transform.origin), hash);
		for (int i = 0; i < 3; i++) {
			hash = hash_murmur3_one_64(HashMapHasherDefault::hash(instance.transform.basis.rows[i]), hash);
		}

		instances.push_back(instance);
		instances_data.push_back(data);
	}

	p_buffers->content_hash = content_hash;

	bool textures_changed = textures.size() != p_buffers->material_textures.size();
	for (uint32_t i = 0; i < textures.size() && !textures_changed; i++) {
		textures_changed = textures[i] != p_buffers->material_textures[i];
	}
	if (textures_changed) {
		p_buffers->material_textures = textures;
		if (p_buffers->materials_set.is_valid() && RD::get_singleton()->uniform_set_is_valid(p_buffers->materials_set)) {
			RD::get_singleton()->free_rid(p_buffers->materials_set);
		}
		p_buffers->materials_set = RID();
	}

	if (p_buffers->tlas.is_valid() && p_buffers->scene_hash == hash) {
		return; // Nothing moved.
	}
	p_buffers->scene_hash = hash;

	if (p_buffers->tlas.is_null() || p_buffers->max_instances < instances.size()) {
		if (p_buffers->tlas.is_valid()) {
			RD::get_singleton()->free_rid(p_buffers->tlas);
			RD::get_singleton()->free_rid(p_buffers->instances_buffer);
		}
		p_buffers->max_instances = Math::next_power_of_2(MAX(instances.size(), 64u));
		p_buffers->tlas = RD::get_singleton()->tlas_create(p_buffers->max_instances, RD::ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT);
		p_buffers->instances_buffer = RD::get_singleton()->storage_buffer_create(p_buffers->max_instances * sizeof(InstanceData));
	}

	if (instances_data.size() > 0) {
		RD::get_singleton()->buffer_update(p_buffers->instances_buffer, 0, instances_data.size() * sizeof(InstanceData), instances_data.ptr());
	}
	RD::get_singleton()->tlas_build(p_buffers->tlas, instances);
}

RID ProbeGI::_get_materials_set(Buffers *p_buffers, RID p_shader) {
	// The set is compatible with every shader that uses it.
	if (p_buffers->materials_set.is_null() || !RD::get_singleton()->uniform_set_is_valid(p_buffers->materials_set)) {
		const RID white = TextureStorage::get_singleton()->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
		RD::Uniform textures;
		textures.uniform_type = RD::UNIFORM_TYPE_TEXTURE;
		textures.binding = 0;
		for (uint32_t i = 0; i < MAX_MATERIAL_TEXTURES; i++) {
			const RID texture = i < p_buffers->material_textures.size() ? p_buffers->material_textures[i] : RID();
			textures.append_id(texture.is_valid() && RD::get_singleton()->texture_is_valid(texture) ? texture : white);
		}
		LocalVector<RD::Uniform> uniforms;
		uniforms.push_back(textures);
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, MaterialStorage::get_singleton()->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED)));
		p_buffers->materials_set = RD::get_singleton()->uniform_set_create(uniforms, p_shader, 2);
	}
	return p_buffers->materials_set;
}

void ProbeGI::update(Ref<Buffers> p_buffers, Ref<GI::SDFGI> p_sdfgi, const RenderDataRD *p_render_data, SkyRD::Sky *p_sky, const LocalVector<Surface> &p_surfaces) {
	ERR_FAIL_COND(p_buffers.is_null() || p_sdfgi.is_null());
	RendererSceneRenderRD *scene_render = RendererSceneRenderRD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	TextureStorage *texture_storage = TextureStorage::get_singleton();
	MaterialStorage *material_storage = MaterialStorage::get_singleton();
	const RID env = p_render_data->environment;

	RD::get_singleton()->draw_command_begin_label("Probe GI Update");
	RENDER_TIMESTAMP("Probe GI Scene");

	const bool hardware = uses_hardware(scene_render->environment_get_probe_gi_tracing(env));
	const uint32_t ray_count = CLAMP(scene_render->environment_get_probe_gi_rays_per_probe(env), 1, (int)MAX_RAYS_PER_PROBE);
	if (p_buffers->rays_per_probe != ray_count) {
		if (p_buffers->rays_buffer.is_valid()) {
			RD::get_singleton()->free_rid(p_buffers->rays_buffer);
		}
		p_buffers->rays_per_probe = ray_count;
		// Reused by every cascade.
		p_buffers->rays_buffer = RD::get_singleton()->storage_buffer_create(PROBE_COUNT * ray_count * sizeof(float) * 4);
	}

	p_buffers->hardware = hardware;
	p_buffers->reference_tracing = hardware && scene_render->environment_get_probe_gi_tracing(env) == RSE::ENV_PROBE_GI_TRACING_REFERENCE;
	if (hardware) {
		float exposure_normalization = 1.0;
		if (p_render_data->camera_attributes.is_valid()) {
			exposure_normalization = RSG::camera_attributes->camera_attributes_get_exposure_normalization_factor(p_render_data->camera_attributes);
		}
		_update_scene(p_buffers.ptr(), p_surfaces, exposure_normalization);
	}

	{
		DataUBO data;
		memset(&data, 0, sizeof(DataUBO));
		const int32_t probe_cells = GI::SDFGI::CASCADE_SIZE / GI::SDFGI::PROBE_DIVISOR;
		for (uint32_t i = 0; i < p_buffers->cascade_count; i++) {
			const GI::SDFGI::Cascade &sdfgi_cascade = p_sdfgi->cascades[i];
			Buffers::Cascade &cascade = p_buffers->cascades[i];
			DataUBO::Cascade &c = data.cascades[i];

			const Vector3i corner = sdfgi_cascade.position - Vector3i(1, 1, 1) * (GI::SDFGI::CASCADE_SIZE / 2);
			const Vector3i base = corner / probe_cells; // Always a multiple.
			const Vector3 origin = Vector3(corner) * sdfgi_cascade.cell_size;
			const Vector3 origin_from_camera = origin - p_render_data->scene_data->cam_transform.origin;
			for (int j = 0; j < 3; j++) {
				c.origin[j] = origin[j];
				c.base[j] = base[j];
				c.prev_base[j] = cascade.prev_base[j];
				c.origin_from_camera[j] = origin_from_camera[j];
			}
			c.spacing = sdfgi_cascade.cell_size * probe_cells;
			c.cell_size = sdfgi_cascade.cell_size;
			c.reset = !cascade.valid;

			// The closest cascade is always updated, the others take turns unless they moved.
			cascade.update = i == 0 || !cascade.valid || cascade.prev_base != base || i == 1 + p_buffers->frame % (p_buffers->cascade_count - 1);
			if (cascade.update) {
				cascade.prev_base = base;
				cascade.valid = true;
			}
		}
		p_buffers->frame++;
		data.cascade_count = p_buffers->cascade_count;
		data.energy = scene_render->environment_get_probe_gi_energy(env);
		data.normal_bias = 0.25;
		RD::get_singleton()->buffer_update(p_buffers->data_ubo, 0, sizeof(DataUBO), &data);
	}

	TracePushConstant trace_push_constant;
	memset(&trace_push_constant, 0, sizeof(TracePushConstant));
	trace_push_constant.ray_count = ray_count;
	trace_push_constant.light_count = _update_lights(p_buffers.ptr(), p_render_data);
	if (!hardware) {
		p_buffers->shadow_atlas = _update_shadow_maps(p_buffers.ptr(), p_render_data);
	}
	trace_push_constant.frame = RSG::rasterizer->get_frame_number();

	// Sky.
	RID sky_texture = texture_storage->texture_rd_get_default(sky_use_octmap_array ? TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE : TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
	trace_push_constant.sky_energy = scene_render->environment_get_bg_energy_multiplier(env);
	const RSE::EnvironmentBG background = scene_render->environment_get_background(env);
	if (background == RSE::ENV_BG_CLEAR_COLOR || background == RSE::ENV_BG_COLOR) {
		const Color color = (background == RSE::ENV_BG_COLOR ? scene_render->environment_get_bg_color(env) : texture_storage->get_default_clear_color()).srgb_to_linear();
		trace_push_constant.sky_mode = SKY_MODE_COLOR;
		trace_push_constant.sky_color[0] = color.r;
		trace_push_constant.sky_color[1] = color.g;
		trace_push_constant.sky_color[2] = color.b;
	} else if (background == RSE::ENV_BG_SKY && p_sky && p_sky->radiance.is_valid()) {
		trace_push_constant.sky_mode = SKY_MODE_SKY;
		trace_push_constant.sky_border_size[0] = p_sky->uv_border_size;
		trace_push_constant.sky_border_size[1] = 1.0 - p_sky->uv_border_size * 2.0;
		const Quaternion orientation = scene_render->environment_get_sky_orientation(env).get_quaternion().inverse();
		trace_push_constant.sky_orientation[0] = orientation.x;
		trace_push_constant.sky_orientation[1] = orientation.y;
		trace_push_constant.sky_orientation[2] = orientation.z;
		trace_push_constant.sky_orientation[3] = orientation.w;
		sky_texture = p_sky->radiance;
	}

	// The rays traced from the screen need the same data.
	p_buffers->short_ray_length = scene_render->environment_get_probe_gi_short_ray_length(env);
	p_buffers->light_count = trace_push_constant.light_count;
	p_buffers->sky_texture = sky_texture;
	p_buffers->sky_version = p_sky ? p_sky->radiance_version : 0;
	p_buffers->sky_mode = trace_push_constant.sky_mode;
	memcpy(p_buffers->sky_orientation, trace_push_constant.sky_orientation, sizeof(p_buffers->sky_orientation));
	memcpy(p_buffers->sky_color, trace_push_constant.sky_color, sizeof(p_buffers->sky_color));
	memcpy(p_buffers->sky_border_size, trace_push_constant.sky_border_size, sizeof(p_buffers->sky_border_size));
	p_buffers->sky_energy = trace_push_constant.sky_energy;

	if (p_buffers->uses_last_frame() && p_buffers->radiance.is_null()) {
		RD::TextureFormat tf;
		tf.texture_type = RD::TEXTURE_TYPE_2D_ARRAY;
		tf.array_layers = p_buffers->cascade_count;
		tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
		tf.width = PROBE_AXIS * PROBE_AXIS * (RADIANCE_OCT_SIZE + 2);
		tf.height = PROBE_AXIS * (RADIANCE_OCT_SIZE + 2);
		tf.format = RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
		p_buffers->radiance = RD::get_singleton()->texture_create(tf, RD::TextureView());
		RD::get_singleton()->set_resource_name(p_buffers->radiance, "Probe GI Radiance");
		RD::get_singleton()->texture_clear(p_buffers->radiance, Color(0, 0, 0, 0), 0, 1, 0, tf.array_layers);
	} else if (!p_buffers->uses_last_frame() && p_buffers->radiance.is_valid()) {
		RD::get_singleton()->free_rid(p_buffers->radiance);
		p_buffers->radiance = RID();
	}

	// Uniform random rotation (Shoemake).
	{
		const float u = random.randf();
		const float a = random.randf() * Math::TAU;
		const float b = random.randf() * Math::TAU;
		trace_push_constant.rotation[0] = Math::sqrt(1.0f - u) * Math::sin(a);
		trace_push_constant.rotation[1] = Math::sqrt(1.0f - u) * Math::cos(a);
		trace_push_constant.rotation[2] = Math::sqrt(u) * Math::sin(b);
		trace_push_constant.rotation[3] = Math::sqrt(u) * Math::cos(b);
	}

	const RID linear_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	const RID linear_mipmap_sampler = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);

	const TraceMode trace_mode = hardware ? TRACE_MODE_RAY_QUERY : TRACE_MODE_DISTANCE_FIELDS;
	const RID trace_shader_rd = trace_shader.version_get_shader(trace_shader_version, trace_mode);

	LocalVector<RD::Uniform> trace_uniforms;
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, p_buffers->data_ubo));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, linear_sampler));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 2, p_buffers->irradiance));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 3, p_buffers->distance));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 4, p_buffers->voxel_sdf));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 5, p_buffers->voxel_albedo));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 6, p_buffers->voxel_emission));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 7, p_buffers->voxel_emission_aniso));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 8, p_buffers->rays_buffer));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 9, p_buffers->lights_buffer));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 12, p_buffers->voxel_facing));
	trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 13, p_buffers->offsets));
	if (hardware) {
		trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 10, p_buffers->tlas));
		trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 11, p_buffers->instances_buffer));
	}
	if (!hardware) {
		trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 23, p_buffers->shadow_atlas));
		trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 24, p_buffers->shadow_maps_ubo));
	}
	const RID trace_set = uniform_set_cache->get_cache_vec(trace_shader_rd, 0, trace_uniforms);
	const RID sky_set = uniform_set_cache->get_cache(trace_shader_rd, 1, RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 0, sky_texture), RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, linear_mipmap_sampler));

	const RID blend_textures[BLEND_MODE_MAX] = { p_buffers->irradiance, p_buffers->distance, p_buffers->offsets, p_buffers->radiance };
	const int blend_sizes[BLEND_MODE_MAX] = { IRRADIANCE_OCT_SIZE + 2, DISTANCE_OCT_SIZE + 2, 1, RADIANCE_OCT_SIZE + 2 };

	BlendPushConstant blend_push_constant;
	memset(&blend_push_constant, 0, sizeof(BlendPushConstant));
	memcpy(blend_push_constant.rotation, trace_push_constant.rotation, sizeof(float) * 4);
	blend_push_constant.ray_count = ray_count;
	blend_push_constant.max_frames = MAX_FRAMES;

	for (uint32_t i = 0; i < p_buffers->cascade_count; i++) {
		if (!p_buffers->cascades[i].update) {
			continue;
		}
		trace_push_constant.cascade = i;
		RENDER_TIMESTAMP("Probe GI Trace");
		RD::ComputeListID compute_list = RD::get_singleton()->compute_list_begin();
		RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, trace_pipelines[trace_mode].get_rid());
		RD::get_singleton()->compute_list_bind_uniform_set(compute_list, trace_set, 0);
		RD::get_singleton()->compute_list_bind_uniform_set(compute_list, sky_set, 1);
		if (hardware) {
			RD::get_singleton()->compute_list_bind_uniform_set(compute_list, _get_materials_set(p_buffers.ptr(), trace_shader_rd), 2);
		}
		RD::get_singleton()->compute_list_set_push_constant(compute_list, &trace_push_constant, sizeof(TracePushConstant));
		RD::get_singleton()->compute_list_dispatch_threads(compute_list, ray_count, PROBE_COUNT, 1);
		RD::get_singleton()->compute_list_end();

		RENDER_TIMESTAMP("Probe GI Blend");
		blend_push_constant.cascade = i;
		compute_list = RD::get_singleton()->compute_list_begin();
		for (int j = 0; j < BLEND_MODE_MAX; j++) {
			if (blend_textures[j].is_null()) {
				continue;
			}
			const RID blend_set = uniform_set_cache->get_cache(blend_shader.version_get_shader(blend_shader_version, j), 0,
					RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, p_buffers->data_ubo),
					RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, p_buffers->rays_buffer),
					RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 3, blend_textures[j]));
			RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, blend_pipelines[j].get_rid());
			RD::get_singleton()->compute_list_bind_uniform_set(compute_list, blend_set, 0);
			RD::get_singleton()->compute_list_set_push_constant(compute_list, &blend_push_constant, sizeof(BlendPushConstant));
			RD::get_singleton()->compute_list_dispatch_threads(compute_list, PROBE_AXIS * PROBE_AXIS * blend_sizes[j], PROBE_AXIS * blend_sizes[j], 1);
		}
		RD::get_singleton()->compute_list_end();
	}

	RD::get_singleton()->draw_command_end_label();
}

void ProbeGI::_light_screen(Buffers *p_buffers, RID p_depth, RID p_normal_roughness, RID p_ambient, RID p_reflection, RID p_scene_data_ubo, RID p_last_frame, const Size2i &p_size, uint32_t p_view, const Projection &p_projection, const Transform3D &p_cam_transform, bool p_half_resolution) {
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	const RID linear_sampler = MaterialStorage::get_singleton()->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	const RID linear_mipmap_sampler = MaterialStorage::get_singleton()->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	const Size2i size = p_half_resolution ? Size2i(p_size.x >> 1, p_size.y >> 1) : p_size;
	const int pipeline = p_half_resolution ? 1 : 0;
	const uint64_t frame = RSG::rasterizer->get_frame_number();

	RD::get_singleton()->draw_command_begin_label("Probe GI Screen");
	RENDER_TIMESTAMP("Probe GI Screen");

	Buffers::History &history = p_buffers->history[p_view];
	if (history.size != size) {
		history.free();
		history.size = size;
		RD::TextureFormat tf;
		tf.width = size.x;
		tf.height = size.y;
		tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT;
		for (int i = 0; i < 2; i++) {
			tf.format = RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
			history.color[i] = RD::get_singleton()->texture_create(tf, RD::TextureView());
			RD::get_singleton()->set_resource_name(history.color[i], "Probe GI Screen Color");
			tf.format = RD::DATA_FORMAT_R16G16_SFLOAT;
			history.moments[i] = RD::get_singleton()->texture_create(tf, RD::TextureView());
			RD::get_singleton()->set_resource_name(history.moments[i], "Probe GI Screen Moments");
			tf.format = RD::DATA_FORMAT_R32_UINT;
			history.surface[i] = RD::get_singleton()->texture_create(tf, RD::TextureView());
			RD::get_singleton()->set_resource_name(history.surface[i], "Probe GI Screen Surface");
		}
	}

	Buffers::History::Correction &correction = history.correction;
	const Size2i correction_size = !p_buffers->uses_short_rays() ? size / CORRECTION_BLOCK_SIZE : Size2i();
	if (correction.size != correction_size) {
		correction.free();
		if (correction_size.x > 0 && correction_size.y > 0) {
			correction.size = correction_size;
			RD::TextureFormat tf;
			tf.width = correction_size.x;
			tf.height = correction_size.y;
			tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
			for (int i = 0; i < 2; i++) {
				tf.format = RD::DATA_FORMAT_R16G16B16A16_SFLOAT;
				for (RID *rid : { &correction.exact_light[i], &correction.rough_light[i], &correction.filtered_exact_light[i], &correction.filtered_rough_light[i] }) {
					*rid = RD::get_singleton()->texture_create(tf, RD::TextureView());
					RD::get_singleton()->set_resource_name(*rid, "Probe GI Correction Light");
				}
				tf.format = RD::DATA_FORMAT_R32_UINT;
				correction.surface[i] = RD::get_singleton()->texture_create(tf, RD::TextureView());
				RD::get_singleton()->set_resource_name(correction.surface[i], "Probe GI Correction Surface");
				RD::get_singleton()->texture_clear(correction.surface[i], Color(0, 0, 0, 0), 0, 1, 0, 1);
			}
		}
	}

	const int current = frame & 1;
	const bool history_valid = history.valid && frame - history.frame <= 1;

	RD::ComputeListID compute_list = RD::get_singleton()->compute_list_begin();

	{
		const bool short_rays = p_buffers->uses_short_rays();
		const TraceMode trace_mode = p_buffers->hardware ? TRACE_MODE_RAY_QUERY : TRACE_MODE_DISTANCE_FIELDS;
		const RID shader_rd = short_rays ? short_rays_shader.version_get_shader(short_rays_shader_version, SHORT_RAYS_MODE_ALL) : resolve_shader.version_get_shader(resolve_shader_version, trace_mode);
		LocalVector<RD::Uniform> uniforms;
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, p_buffers->data_ubo));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, linear_sampler));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 2, p_buffers->irradiance));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 3, p_buffers->distance));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 4, p_buffers->voxel_sdf));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 5, p_buffers->voxel_albedo));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 6, p_buffers->voxel_emission));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 7, p_buffers->voxel_emission_aniso));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 9, p_buffers->lights_buffer));
		if (p_buffers->hardware) {
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 10, p_buffers->tlas));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 11, p_buffers->instances_buffer));
		}
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 12, p_buffers->voxel_facing));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 13, p_buffers->offsets));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 14, p_normal_roughness));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 15, p_ambient));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 16, p_reflection));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 17, p_scene_data_ubo));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 18, p_depth));

		ScreenPushConstant push_constant = {};
		push_constant.view_index = p_view;
		push_constant.light_count = p_buffers->light_count;
		push_constant.frame = frame;
		memcpy(push_constant.sky_orientation, p_buffers->sky_orientation, sizeof(push_constant.sky_orientation));
		memcpy(push_constant.sky_color, p_buffers->sky_color, sizeof(push_constant.sky_color));
		push_constant.sky_mode = p_buffers->sky_mode;
		memcpy(push_constant.sky_border_size, p_buffers->sky_border_size, sizeof(push_constant.sky_border_size));
		push_constant.sky_energy = p_buffers->sky_energy;
		push_constant.ray_length = p_buffers->short_ray_length;
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 19, history.color[0]));
		uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 20, history.surface[1 - current]));
		if (!short_rays) {
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 21, p_buffers->radiance));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 22, p_last_frame.is_valid() ? p_last_frame : TextureStorage::get_singleton()->texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_BLACK)));
		}
		if (!p_buffers->hardware) {
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 23, p_buffers->shadow_atlas));
			uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 24, p_buffers->shadow_maps_ubo));
		}
		if (history_valid && (short_rays || p_last_frame.is_valid())) {
			const Transform3D to_previous = history.cam_transform.affine_inverse();
			const Projection to_clip = history.projection * Projection(to_previous);
			for (int i = 0; i < 4; i++) {
				push_constant.previous_x[i] = to_clip.columns[i][0];
				push_constant.previous_y[i] = to_clip.columns[i][1];
				push_constant.previous_w[i] = to_clip.columns[i][3];
				push_constant.previous_depth[i] = i < 3 ? -to_previous.basis.rows[2][i] : -to_previous.origin.z; // Forward is -Z.
			}
		}

		RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, (short_rays ? short_rays_pipelines[SHORT_RAYS_MODE_ALL][pipeline] : resolve_pipelines[trace_mode][pipeline]).get_rid());
		RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set_cache->get_cache_vec(shader_rd, 0, uniforms), 0);
		RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set_cache->get_cache(shader_rd, 1, RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 0, p_buffers->sky_texture), RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, linear_mipmap_sampler)), 1);
		if (p_buffers->hardware) {
			RD::get_singleton()->compute_list_bind_uniform_set(compute_list, _get_materials_set(p_buffers, shader_rd), 2);
		}
		RD::get_singleton()->compute_list_set_push_constant(compute_list, &push_constant, sizeof(ScreenPushConstant));
		RD::get_singleton()->compute_list_dispatch_threads(compute_list, size.x, size.y, 1);
		RD::get_singleton()->compute_list_add_barrier(compute_list);

		if (correction.size != Size2i()) {
			RD::get_singleton()->compute_list_end();
			RENDER_TIMESTAMP("Probe GI Correction");
			compute_list = RD::get_singleton()->compute_list_begin();

			// Without hardware ray tracing, the voxels are not exact either. But they know what the screen doesn't.
			const RID trace_shader_rd = p_buffers->hardware ? short_rays_shader.version_get_shader(short_rays_shader_version, SHORT_RAYS_MODE_CORRECTION) : resolve_shader.version_get_shader(resolve_shader_version, RESOLVE_MODE_CORRECTION);
			LocalVector<RD::Uniform> trace_uniforms;
			for (const RD::Uniform &uniform : uniforms) {
				if (uniform.binding != 15 && uniform.binding != 16 && (uniform.binding < 21 || !p_buffers->hardware)) { // The same data, but other results.
					trace_uniforms.push_back(uniform);
				}
			}
			trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 15, p_ambient));
			trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 25, correction.exact_light[1 - current]));
			trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 26, correction.rough_light[1 - current]));
			trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 27, correction.surface[1 - current]));
			trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 28, correction.exact_light[current]));
			trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 29, correction.rough_light[current]));
			trace_uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 30, correction.surface[current]));
			RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, (p_buffers->hardware ? short_rays_pipelines[SHORT_RAYS_MODE_CORRECTION] : resolve_pipelines[RESOLVE_MODE_CORRECTION])[pipeline].get_rid());
			RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set_cache->get_cache_vec(trace_shader_rd, 0, trace_uniforms), 0);
			RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set_cache->get_cache(trace_shader_rd, 1, RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 0, p_buffers->sky_texture), RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, linear_mipmap_sampler)), 1);
			if (p_buffers->hardware) {
				RD::get_singleton()->compute_list_bind_uniform_set(compute_list, _get_materials_set(p_buffers, trace_shader_rd), 2);
			}
			RD::get_singleton()->compute_list_set_push_constant(compute_list, &push_constant, sizeof(ScreenPushConstant));
			RD::get_singleton()->compute_list_dispatch_threads(compute_list, correction.size.x, correction.size.y, 1);
			RD::get_singleton()->compute_list_add_barrier(compute_list);

			CorrectionPushConstant correction_push_constant = {};
			correction_push_constant.view_index = p_view;
			RID exact_light = correction.exact_light[current];
			RID rough_light = correction.rough_light[current];
			const RID filter_shader_rd = correction_shader.version_get_shader(correction_shader_version, CORRECTION_MODE_FILTER);
			RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, correction_pipelines[CORRECTION_MODE_FILTER][pipeline].get_rid());
			for (int i = 0; i < CORRECTION_FILTER_PASSES; i++) {
				const RID uniform_set = uniform_set_cache->get_cache(filter_shader_rd, 0,
						RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, p_scene_data_ubo),
						RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 1, exact_light),
						RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 2, rough_light),
						RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 3, correction.surface[current]),
						RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 4, correction.filtered_exact_light[i & 1]),
						RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 5, correction.filtered_rough_light[i & 1]));
				exact_light = correction.filtered_exact_light[i & 1];
				rough_light = correction.filtered_rough_light[i & 1];
				correction_push_constant.step_size = 1 << i;
				RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set, 0);
				RD::get_singleton()->compute_list_set_push_constant(compute_list, &correction_push_constant, sizeof(CorrectionPushConstant));
				RD::get_singleton()->compute_list_dispatch_threads(compute_list, correction.size.x, correction.size.y, 1);
				RD::get_singleton()->compute_list_add_barrier(compute_list);
			}

			const RID apply_uniform_set = uniform_set_cache->get_cache(correction_shader.version_get_shader(correction_shader_version, CORRECTION_MODE_APPLY), 0,
					RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, p_scene_data_ubo),
					RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 1, exact_light),
					RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 2, rough_light),
					RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 3, correction.surface[current]),
					RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 4, p_ambient),
					RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 5, p_depth),
					RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 6, p_normal_roughness));
			RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, correction_pipelines[CORRECTION_MODE_APPLY][pipeline].get_rid());
			RD::get_singleton()->compute_list_bind_uniform_set(compute_list, apply_uniform_set, 0);
			RD::get_singleton()->compute_list_set_push_constant(compute_list, &correction_push_constant, sizeof(CorrectionPushConstant));
			RD::get_singleton()->compute_list_dispatch_threads(compute_list, size.x, size.y, 1);
			RD::get_singleton()->compute_list_add_barrier(compute_list);
		}
	}

	DenoisePushConstant push_constant = {};
	push_constant.view_index = p_view;
	push_constant.max_frames = SHORT_RAYS_MAX_FRAMES;
	push_constant.frame = frame;
	push_constant.history_valid = history_valid;
	{
		const Transform3D to_previous = history.cam_transform.affine_inverse() * p_cam_transform;
		MaterialStorage::store_camera(history.projection * Projection(to_previous), push_constant.reprojection);
		// Forward is -Z.
		push_constant.previous_depth[0] = -to_previous.basis.rows[2][0];
		push_constant.previous_depth[1] = -to_previous.basis.rows[2][1];
		push_constant.previous_depth[2] = -to_previous.basis.rows[2][2];
		push_constant.previous_depth[3] = -to_previous.origin.z;
	}
	history.projection = p_projection;
	history.cam_transform = p_cam_transform;
	history.frame = frame;
	history.valid = true;

	{
		RD::get_singleton()->compute_list_end();
		RENDER_TIMESTAMP("Probe GI Temporal Denoise");
		compute_list = RD::get_singleton()->compute_list_begin();
		const RID shader_rd = denoise_shader.version_get_shader(denoise_shader_version, DENOISE_MODE_TEMPORAL);
		const RID uniform_set = uniform_set_cache->get_cache(shader_rd, 0,
				RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, p_scene_data_ubo),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 1, p_ambient),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 2, p_depth),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 3, p_normal_roughness),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 4, history.color[0]),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 5, history.moments[1 - current]),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 6, history.surface[1 - current]),
				RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 7, history.color[1]),
				RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 8, history.moments[current]),
				RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 9, history.surface[current]));
		RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, denoise_pipelines[DENOISE_MODE_TEMPORAL][pipeline].get_rid());
		RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set, 0);
		RD::get_singleton()->compute_list_set_push_constant(compute_list, &push_constant, sizeof(DenoisePushConstant));
		RD::get_singleton()->compute_list_dispatch_threads(compute_list, size.x, size.y, 1);
		RD::get_singleton()->compute_list_add_barrier(compute_list);
	}

	RD::get_singleton()->compute_list_end();
	RENDER_TIMESTAMP("Probe GI Spatial Denoise");
	compute_list = RD::get_singleton()->compute_list_begin();

	// The result of the first pass is what the next frame continues from.
	const RID chain[] = { history.color[1], history.color[0], p_ambient, history.color[1], p_ambient };
	const int pass_count = std_size(chain) - 1;
	const RID shader_rd = denoise_shader.version_get_shader(denoise_shader_version, DENOISE_MODE_SPATIAL);
	RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, denoise_pipelines[DENOISE_MODE_SPATIAL][pipeline].get_rid());
	for (int i = 0; i < pass_count; i++) {
		const RID uniform_set = uniform_set_cache->get_cache(shader_rd, 0,
				RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, p_scene_data_ubo),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 1, chain[i]),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 2, history.moments[current]),
				RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 3, history.surface[current]),
				RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 4, chain[i + 1]),
				RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 5, p_reflection));
		push_constant.step_size = 1 << i;
		push_constant.last_pass = i == pass_count - 1;
		RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set, 0);
		RD::get_singleton()->compute_list_set_push_constant(compute_list, &push_constant, sizeof(DenoisePushConstant));
		RD::get_singleton()->compute_list_dispatch_threads(compute_list, size.x, size.y, 1);
		RD::get_singleton()->compute_list_add_barrier(compute_list);
	}
	RD::get_singleton()->compute_list_end();

	RD::get_singleton()->draw_command_end_label();
}

void ProbeGI::_trace_reference(Buffers *p_buffers, RID p_depth, RID p_normal_roughness, RID p_ambient, RID p_reflection, RID p_scene_data_ubo, const Size2i &p_size, uint32_t p_view, const Projection &p_projection, const Transform3D &p_cam_transform, bool p_half_resolution) {
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	const RID linear_sampler = MaterialStorage::get_singleton()->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	const RID linear_mipmap_sampler = MaterialStorage::get_singleton()->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	const Size2i size = p_half_resolution ? Size2i(p_size.x >> 1, p_size.y >> 1) : p_size;

	RD::get_singleton()->draw_command_begin_label("Probe GI Reference");
	RENDER_TIMESTAMP("Probe GI Reference");

	Buffers::Reference &reference = p_buffers->references[p_view];
	if (reference.size != size) {
		reference.free();
		reference.size = size;
		RD::TextureFormat tf;
		tf.width = size.x;
		tf.height = size.y;
		tf.usage_bits = RD::TEXTURE_USAGE_STORAGE_BIT;
		tf.format = RD::DATA_FORMAT_R32G32B32A32_SFLOAT;
		reference.accumulated = RD::get_singleton()->texture_create(tf, RD::TextureView());
		RD::get_singleton()->set_resource_name(reference.accumulated, "Probe GI Reference");
	}

	ReferencePushConstant push_constant = {};
	push_constant.view_index = p_view;
	push_constant.light_count = p_buffers->light_count;
	memcpy(push_constant.sky_orientation, p_buffers->sky_orientation, sizeof(push_constant.sky_orientation));
	memcpy(push_constant.sky_color, p_buffers->sky_color, sizeof(push_constant.sky_color));
	push_constant.sky_mode = p_buffers->sky_mode;
	memcpy(push_constant.sky_border_size, p_buffers->sky_border_size, sizeof(push_constant.sky_border_size));
	push_constant.sky_energy = p_buffers->sky_energy;

	// Start again when anything changes.
	uint64_t hash = hash_murmur3_buffer(&push_constant, sizeof(ReferencePushConstant), p_buffers->scene_hash);
	hash = hash_murmur3_one_64(p_buffers->scene_hash, hash);
	hash = hash_murmur3_one_64(p_buffers->lights_hash, hash);
	hash = hash_murmur3_one_64(p_buffers->content_hash, hash);
	hash = hash_murmur3_one_64(p_buffers->sky_texture.get_id(), hash);
	hash = hash_murmur3_one_64(p_buffers->sky_version, hash);
	hash = hash_murmur3_one_64(hash_murmur3_buffer(&p_cam_transform, sizeof(Transform3D)), hash);
	Projection projection = p_projection;
	projection.columns[2][0] = 0.0; // Changed every frame by TAA.
	projection.columns[2][1] = 0.0;
	hash = hash_murmur3_one_64(hash_murmur3_buffer(&projection, sizeof(Projection)), hash);
	if (reference.hash != hash) {
		reference.hash = hash;
		reference.frames = 0;
	}
	push_constant.frame = RSG::rasterizer->get_frame_number();
	push_constant.accumulated_frames = reference.frames++;

	const RID shader_rd = reference_shader.version_get_shader(reference_shader_version, 0);
	LocalVector<RD::Uniform> uniforms;
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 0, p_buffers->data_ubo));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, linear_sampler));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 2, p_buffers->irradiance));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 3, p_buffers->distance));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 4, p_buffers->voxel_sdf));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 5, p_buffers->voxel_albedo));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 6, p_buffers->voxel_emission));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 7, p_buffers->voxel_emission_aniso));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 8, reference.accumulated));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 9, p_buffers->lights_buffer));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_ACCELERATION_STRUCTURE, 10, p_buffers->tlas));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 11, p_buffers->instances_buffer));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 12, p_buffers->voxel_facing));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 13, p_buffers->offsets));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 14, p_normal_roughness));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 15, p_ambient));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 16, p_reflection));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_UNIFORM_BUFFER, 17, p_scene_data_ubo));
	uniforms.push_back(RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 18, p_depth));

	RD::ComputeListID compute_list = RD::get_singleton()->compute_list_begin();
	RD::get_singleton()->compute_list_bind_compute_pipeline(compute_list, reference_pipelines[p_half_resolution ? 1 : 0].get_rid());
	RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set_cache->get_cache_vec(shader_rd, 0, uniforms), 0);
	RD::get_singleton()->compute_list_bind_uniform_set(compute_list, uniform_set_cache->get_cache(shader_rd, 1, RD::Uniform(RD::UNIFORM_TYPE_TEXTURE, 0, p_buffers->sky_texture), RD::Uniform(RD::UNIFORM_TYPE_SAMPLER, 1, linear_mipmap_sampler)), 1);
	RD::get_singleton()->compute_list_bind_uniform_set(compute_list, _get_materials_set(p_buffers, shader_rd), 2);
	RD::get_singleton()->compute_list_set_push_constant(compute_list, &push_constant, sizeof(ReferencePushConstant));
	RD::get_singleton()->compute_list_dispatch_threads(compute_list, size.x, size.y, 1);
	RD::get_singleton()->compute_list_end();

	RD::get_singleton()->draw_command_end_label();
}

void ProbeGI::resolve(Ref<Buffers> p_buffers, RID p_depth, RID p_normal_roughness, RID p_ambient, RID p_reflection, RID p_scene_data_ubo, RID p_last_frame, const Size2i &p_size, uint32_t p_view, const Projection &p_projection, const Transform3D &p_cam_transform, bool p_half_resolution) {
	if (p_buffers->reference_tracing) {
		p_buffers->history[p_view].free();
		_trace_reference(p_buffers.ptr(), p_depth, p_normal_roughness, p_ambient, p_reflection, p_scene_data_ubo, p_size, p_view, p_projection, p_cam_transform, p_half_resolution);
		return;
	}
	p_buffers->references[p_view].free();
	_light_screen(p_buffers.ptr(), p_depth, p_normal_roughness, p_ambient, p_reflection, p_scene_data_ubo, p_last_frame, p_size, p_view, p_projection, p_cam_transform, p_half_resolution);
}

void ProbeGI::init(SkyRD *p_sky) {
	hardware_supported = RD::get_singleton()->has_feature(RD::SUPPORTS_RAY_QUERY) && RD::get_singleton()->has_feature(RD::SUPPORTS_BUFFER_DEVICE_ADDRESS) && RD::get_singleton()->limit_get(RD::LIMIT_MAX_TEXTURES_PER_SHADER_STAGE) >= MAX_MATERIAL_TEXTURES + 32;
	sky_use_octmap_array = p_sky->sky_use_octmap_array;

	String defines;
	defines += "\n#define PROBE_AXIS " + itos(PROBE_AXIS) + "\n";
	defines += "#define IRRADIANCE_OCT_SIZE " + itos(IRRADIANCE_OCT_SIZE) + "\n";
	defines += "#define DISTANCE_OCT_SIZE " + itos(DISTANCE_OCT_SIZE) + "\n";
	defines += "#define RADIANCE_OCT_SIZE " + itos(RADIANCE_OCT_SIZE) + "\n";
	defines += "#define MAX_SHADOW_MAPS " + itos(MAX_SHADOW_MAPS) + "\n";
	defines += "#define MAX_RAYS_PER_PROBE " + itos(MAX_RAYS_PER_PROBE) + "\n";
	defines += "#define MAX_MATERIAL_TEXTURES " + itos(MAX_MATERIAL_TEXTURES) + "\n";
	if (sky_use_octmap_array) {
		defines += "#define USE_RADIANCE_OCTMAP_ARRAY\n";
	}

	const String correction_defines = defines + "#define CORRECTION_BLOCK_SIZE " + itos(CORRECTION_BLOCK_SIZE) + "\n#define CORRECTION_MAX_FRAMES " + itos(CORRECTION_MAX_FRAMES) + "\n";
	{
		Vector<String> modes;
		modes.push_back("");
		modes.push_back("\n#define TRACE_HARDWARE\n");
		trace_shader.initialize(modes, defines);
		trace_shader.set_variant_enabled(TRACE_MODE_RAY_QUERY, hardware_supported);
		trace_shader_version = trace_shader.version_create();
		for (int i = 0; i < TRACE_MODE_MAX; i++) {
			if (trace_shader.is_variant_enabled(i)) {
				trace_pipelines[i].create_compute_pipeline(trace_shader.version_get_shader(trace_shader_version, i));
			}
		}
	}
	{
		Vector<String> modes;
		modes.push_back("\n#define MODE_IRRADIANCE\n");
		modes.push_back("\n#define MODE_DISTANCE\n");
		modes.push_back("\n#define MODE_OFFSETS\n");
		modes.push_back("\n#define MODE_RADIANCE\n");
		blend_shader.initialize(modes, defines);
		blend_shader_version = blend_shader.version_create();
		for (int i = 0; i < BLEND_MODE_MAX; i++) {
			blend_pipelines[i].create_compute_pipeline(blend_shader.version_get_shader(blend_shader_version, i));
		}
	}
	{
		Vector<String> modes;
		modes.push_back("");
		modes.push_back("\n#define TRACE_HARDWARE\n");
		modes.push_back("\n#define MODE_CORRECTION\n");
		resolve_shader.initialize(modes, correction_defines);
		resolve_shader.set_variant_enabled(RESOLVE_MODE_RAY_QUERY, hardware_supported);
		resolve_shader_version = resolve_shader.version_create();
		for (int i = 0; i < RESOLVE_MODE_MAX; i++) {
			if (!resolve_shader.is_variant_enabled(i)) {
				continue;
			}
			for (int j = 0; j < 2; j++) {
				RD::PipelineSpecializationConstant half_resolution;
				half_resolution.type = RD::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
				half_resolution.constant_id = 0;
				half_resolution.bool_value = j == 1;
				resolve_pipelines[i][j].create_compute_pipeline(resolve_shader.version_get_shader(resolve_shader_version, i), { half_resolution });
			}
		}
	}
	{
		Vector<String> modes;
		modes.push_back("\n#define TRACE_HARDWARE\n");
		reference_shader.initialize(modes, defines);
		reference_shader.set_variant_enabled(0, hardware_supported);
		reference_shader_version = reference_shader.version_create();

		modes.push_back("\n#define TRACE_HARDWARE\n#define MODE_CORRECTION\n");
		short_rays_shader.initialize(modes, correction_defines);
		for (int i = 0; i < SHORT_RAYS_MODE_MAX; i++) {
			short_rays_shader.set_variant_enabled(i, hardware_supported);
		}
		short_rays_shader_version = short_rays_shader.version_create();

		modes.clear();
		modes.push_back("\n#define MODE_FILTER\n");
		modes.push_back("\n#define MODE_APPLY\n");
		correction_shader.initialize(modes, correction_defines);
		for (int i = 0; i < CORRECTION_MODE_MAX; i++) {
			correction_shader.set_variant_enabled(i, true);
		}
		correction_shader_version = correction_shader.version_create();

		modes.clear();
		modes.push_back("\n#define MODE_TEMPORAL\n");
		modes.push_back("\n#define MODE_SPATIAL\n");
		denoise_shader.initialize(modes, defines);
		denoise_shader_version = denoise_shader.version_create();

		for (int i = 0; i < 2; i++) {
			RD::PipelineSpecializationConstant half_resolution;
			half_resolution.type = RD::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
			half_resolution.constant_id = 0;
			half_resolution.bool_value = i == 1;
			if (hardware_supported) {
				for (int j = 0; j < SHORT_RAYS_MODE_MAX; j++) {
					short_rays_pipelines[j][i].create_compute_pipeline(short_rays_shader.version_get_shader(short_rays_shader_version, j), { half_resolution });
				}
				reference_pipelines[i].create_compute_pipeline(reference_shader.version_get_shader(reference_shader_version, 0), { half_resolution });
			}
			for (int j = 0; j < CORRECTION_MODE_MAX; j++) {
				correction_pipelines[j][i].create_compute_pipeline(correction_shader.version_get_shader(correction_shader_version, j), { half_resolution });
			}
			for (int j = 0; j < DENOISE_MODE_MAX; j++) {
				denoise_pipelines[j][i].create_compute_pipeline(denoise_shader.version_get_shader(denoise_shader_version, j), { half_resolution });
			}
		}
	}
}

void ProbeGI::free() {
	for (PipelineDeferredRD &pipeline : trace_pipelines) {
		pipeline.free();
	}
	for (PipelineDeferredRD &pipeline : blend_pipelines) {
		pipeline.free();
	}
	for (PipelineDeferredRD(&pipelines)[2] : resolve_pipelines) {
		for (PipelineDeferredRD &pipeline : pipelines) {
			pipeline.free();
		}
	}
	for (PipelineDeferredRD(&pipelines)[2] : short_rays_pipelines) {
		for (PipelineDeferredRD &pipeline : pipelines) {
			pipeline.free();
		}
	}
	for (PipelineDeferredRD(&pipelines)[2] : correction_pipelines) {
		for (PipelineDeferredRD &pipeline : pipelines) {
			pipeline.free();
		}
	}
	for (PipelineDeferredRD &pipeline : reference_pipelines) {
		pipeline.free();
	}
	for (PipelineDeferredRD(&pipelines)[2] : denoise_pipelines) {
		for (PipelineDeferredRD &pipeline : pipelines) {
			pipeline.free();
		}
	}
	if (trace_shader_version.is_valid()) {
		short_rays_shader.version_free(short_rays_shader_version);
		correction_shader.version_free(correction_shader_version);
		reference_shader.version_free(reference_shader_version);
		denoise_shader.version_free(denoise_shader_version);
		trace_shader.version_free(trace_shader_version);
		blend_shader.version_free(blend_shader_version);
		resolve_shader.version_free(resolve_shader_version);
	}
}
