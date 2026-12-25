/**************************************************************************/
/*  probe_gi.h                                                            */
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

#pragma once

#include "core/math/random_pcg.h"
#include "core/templates/local_vector.h"
#include "servers/rendering/renderer_rd/environment/gi.h"
#include "servers/rendering/renderer_rd/environment/sky.h"
#include "servers/rendering/renderer_rd/pipeline_deferred_rd.h"
#include "servers/rendering/renderer_rd/shaders/environment/probe_gi_blend.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/environment/probe_gi_correction.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/environment/probe_gi_denoise.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/environment/probe_gi_reference.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/environment/probe_gi_resolve.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/environment/probe_gi_short_rays.glsl.gen.h"
#include "servers/rendering/renderer_rd/shaders/environment/probe_gi_trace.glsl.gen.h"
#include "servers/rendering/renderer_rd/storage_rd/render_data_rd.h"
#include "servers/rendering/renderer_rd/storage_rd/render_scene_buffers_rd.h"

#define RB_SCOPE_PROBE_GI SNAME("probe_gi")

namespace RendererRD {

// Real-time global illumination that stores the light in a grid of probes around the camera.
//
// The rays that light the probes can be traced in the distance fields made by SDFGI (any GPU), or against
// the real triangles using ray queries (GPUs with ray tracing). Everything else is shared.
class ProbeGI {
public:
	enum {
		MAX_CASCADES = 8,
		PROBE_AXIS = GI::SDFGI::PROBE_DIVISOR + 1,
		PROBE_COUNT = PROBE_AXIS * PROBE_AXIS * PROBE_AXIS,
		IRRADIANCE_OCT_SIZE = 6,
		DISTANCE_OCT_SIZE = 14,
		RADIANCE_OCT_SIZE = 10,
		MAX_RAYS_PER_PROBE = 512, // Same as the limit in Environment.
		MAX_LIGHTS = 256,
		MAX_SHADOW_MAPS = 4,
		MAX_MATERIAL_TEXTURES = 1024, // Materials with other textures use the voxels.
		SHORT_RAYS_MAX_FRAMES = 16, // Same, but for the light found from the screen.
		CORRECTION_BLOCK_SIZE = 4, // Without short rays, one pixel of each block is traced to correct the others.
		CORRECTION_MAX_FRAMES = 64,
		CORRECTION_FILTER_PASSES = 3,
		MAX_FRAMES = 32, // How many frames are averaged. More is smoother, but reacts slower to changes.
	};

	// A mesh surface in the ray tracing scene.
	struct Surface {
		enum {
			FLAG_TWO_SIDED = 1,
			FLAG_COMPRESSED = 2,
			FLAG_INDEX_16 = 4,
			FLAG_CULL_FRONT = 8,
			FLAG_MATERIAL = 16, // The material below can be used, instead of the voxels.
			FLAG_VERTEX_COLOR = 32,
			FLAG_VERTEX_COLOR_SRGB = 64,
			FLAG_EMISSION_ADD = 128,
		};

		void *mesh_surface = nullptr;
		RID material;
		Transform3D transform;
		uint32_t flags = 0;
	};

	// Everything that belongs to a viewport.
	class Buffers : public RenderBufferCustomDataRD {
		GDCLASS(Buffers, RenderBufferCustomDataRD)

		friend class ProbeGI;

		struct Cascade {
			Vector3i prev_base;
			bool valid = false;
			bool update = false;
		};

		ProbeGI *probe_gi = nullptr;
		uint32_t cascade_count = 0;
		uint32_t frame = 0;
		Cascade cascades[MAX_CASCADES];

		RID voxel_sdf;
		RID voxel_albedo;
		RID voxel_emission;
		RID voxel_emission_aniso;
		RID voxel_facing;

		RID irradiance;
		RID distance;
		RID radiance; // Only without short rays.
		RID offsets;
		RID data_ubo;
		RID lights_buffer;
		RID shadow_maps_ubo;
		LocalVector<RID> shadow_map_lights; // Light instances.
		RID shadow_atlas;
		RID rays_buffer;
		uint32_t rays_per_probe = 0;

		// Used by the last update.
		bool hardware = false;
		float short_ray_length = 0.0;
		uint32_t light_count = 0;
		RID sky_texture;
		uint64_t sky_version = 0;
		uint32_t sky_mode = 0;
		float sky_orientation[4] = {};
		float sky_color[3] = {};
		float sky_border_size[2] = {};
		float sky_energy = 0.0;

		// The light found from the screen in the previous frames.
		struct History {
			RID color[2]; // The first one is kept, the other one is only used while denoising.
			RID moments[2]; // Swapped each frame.
			RID surface[2];
			Size2i size;
			Projection projection;
			Transform3D cam_transform;
			uint64_t frame = 0;
			bool valid = false;

			// Only without short rays. See probe_gi_correction.glsl.
			struct Correction {
				RID exact_light[2]; // Swapped each frame.
				RID rough_light[2];
				RID surface[2];
				RID filtered_exact_light[2]; // Swapped each pass.
				RID filtered_rough_light[2];
				Size2i size;

				void free();
			};
			Correction correction;

			void free();
		};
		History history[RendererSceneRender::MAX_RENDER_VIEWS];

		RID tlas;
		RID instances_buffer;
		uint32_t max_instances = 0;
		uint64_t scene_hash = 0;
		uint64_t content_hash = 0;
		LocalVector<RID> material_textures;
		RID materials_set; // Freed with its textures.

		// Only with reference tracing. Averages every frame until something changes.
		struct Reference {
			RID accumulated;
			Size2i size;
			uint64_t hash = 0;
			uint32_t frames = 0;

			void free();
		};
		Reference references[RendererSceneRender::MAX_RENDER_VIEWS];
		bool reference_tracing = false;
		uint64_t lights_hash = 0;

	public:
		uint32_t get_cascade_count() const { return cascade_count; }
		// True if the picture of the previous frame is used to find the light near each pixel.
		bool uses_last_frame() const { return !reference_tracing && !uses_short_rays(); }
		bool uses_short_rays() const { return hardware && short_ray_length > 0.0; }
		ProbeGI *get_probe_gi() const { return probe_gi; }

		virtual void configure(RenderSceneBuffersRD *p_render_buffers) override {}
		virtual void free_data() override;
		~Buffers();
	};

private:
	struct DataUBO {
		struct Cascade {
			float origin[3];
			float spacing;
			int32_t base[3];
			float cell_size;
			int32_t prev_base[3];
			uint32_t reset;
			float origin_from_camera[3];
			float pad;
		};

		Cascade cascades[MAX_CASCADES];
		uint32_t cascade_count;
		float energy;
		float normal_bias;
		uint32_t pad;
	};

	// The shadow maps of directional lights, which are exact for everything in the view.
	struct ShadowMapsUBO {
		float view_projection[16]; // From world space.
		float view_depth[4];
		float splits[MAX_SHADOW_MAPS][4]; // Until what depth each one is used. 0 if there is none.
		float matrices[MAX_SHADOW_MAPS * 4][16]; // From world space to the atlas.
	};

	struct Light {
		float color[3];
		float energy;

		float direction[3];
		uint32_t has_shadow;

		float position[3];
		float attenuation;

		uint32_t type;
		float cos_spot_angle;
		float inv_spot_attenuation;
		float radius;

		float size; // Tangent of the angular radius for directional lights, radius of the light itself for others.
		int32_t shadow_map; // Index in ShadowMapsUBO, or -1.
		float pad[2];

		float area_width[4];
		float area_height[4];
	};

	struct InstanceData {
		uint64_t vertex_address;
		uint64_t index_address;

		uint64_t attribute_address;
		uint32_t flags;
		uint32_t attribute_stride; // In 32 bit values. The offset of the UVs is in the upper half.

		float uv_decompress[2];
		uint32_t albedo_texture;
		uint32_t emission_texture;

		float albedo[3];
		float layer_reflectance; // Of the dielectric specular layer, averaged over all directions.

		float emission[3]; // Includes the energy.
		float emission_energy;

		float uv_scale[2];
		float uv_offset[2];
	};

	struct TracePushConstant {
		float rotation[4];

		uint32_t cascade;
		uint32_t ray_count;
		uint32_t light_count;
		uint32_t frame;

		float sky_orientation[4];

		float sky_color[3];
		uint32_t sky_mode;

		float sky_border_size[2];
		float sky_energy;
		uint32_t pad;
	};

	enum SkyMode {
		SKY_MODE_NONE,
		SKY_MODE_COLOR,
		SKY_MODE_SKY,
	};

	struct BlendPushConstant {
		float rotation[4];

		uint32_t cascade;
		uint32_t ray_count;
		float max_frames;
		uint32_t pad;
	};

	struct ScreenPushConstant { // For the short rays and the resolve shader.
		uint32_t view_index;
		uint32_t cascade;
		uint32_t light_count;
		uint32_t frame;

		float sky_orientation[4];

		float sky_color[3];
		uint32_t sky_mode;

		float sky_border_size[2];
		float sky_energy;
		float ray_length;

		// Rows of a matrix from world space to the screen of the previous frame.
		float previous_x[4];
		float previous_y[4];
		float previous_depth[4]; // Linear.
		float previous_w[4]; // All zero if there was no previous frame.
	};

	struct ReferencePushConstant {
		uint32_t view_index;
		uint32_t cascade;
		uint32_t light_count;
		uint32_t frame;

		float sky_orientation[4];

		float sky_color[3];
		uint32_t sky_mode;

		float sky_border_size[2];
		float sky_energy;
		uint32_t accumulated_frames;
	};

	struct DenoisePushConstant {
		float reprojection[16];

		float previous_depth[4];

		uint32_t view_index;
		int32_t step_size;
		uint32_t history_valid;
		uint32_t last_pass;

		float max_frames;
		uint32_t frame;
		uint32_t pad[2];
	};

	enum DenoiseMode {
		DENOISE_MODE_TEMPORAL,
		DENOISE_MODE_SPATIAL,
		DENOISE_MODE_MAX,
	};

	enum TraceMode {
		TRACE_MODE_DISTANCE_FIELDS,
		TRACE_MODE_RAY_QUERY,
		TRACE_MODE_MAX,
	};

	enum BlendMode {
		BLEND_MODE_IRRADIANCE,
		BLEND_MODE_DISTANCE,
		BLEND_MODE_OFFSETS,
		BLEND_MODE_RADIANCE, // Only without short rays.
		BLEND_MODE_MAX,
	};

	ProbeGiTraceShaderRD trace_shader;
	RID trace_shader_version;
	PipelineDeferredRD trace_pipelines[TRACE_MODE_MAX];

	ProbeGiBlendShaderRD blend_shader;
	RID blend_shader_version;
	PipelineDeferredRD blend_pipelines[BLEND_MODE_MAX];

	enum ResolveMode {
		RESOLVE_MODE_DISTANCE_FIELDS, // Same order as TraceMode.
		RESOLVE_MODE_RAY_QUERY,
		RESOLVE_MODE_CORRECTION, // Only with distance fields.
		RESOLVE_MODE_MAX,
	};

	ProbeGiResolveShaderRD resolve_shader;
	RID resolve_shader_version;
	PipelineDeferredRD resolve_pipelines[RESOLVE_MODE_MAX][2]; // Full and half resolution.

	enum ShortRaysMode {
		SHORT_RAYS_MODE_ALL,
		SHORT_RAYS_MODE_CORRECTION,
		SHORT_RAYS_MODE_MAX,
	};

	ProbeGiShortRaysShaderRD short_rays_shader; // Only with hardware ray tracing.
	RID short_rays_shader_version;
	PipelineDeferredRD short_rays_pipelines[SHORT_RAYS_MODE_MAX][2]; // Full and half resolution.

	struct CorrectionPushConstant {
		uint32_t view_index;
		int32_t step_size;
		uint32_t pad[2];
	};

	enum CorrectionMode {
		CORRECTION_MODE_FILTER,
		CORRECTION_MODE_APPLY,
		CORRECTION_MODE_MAX,
	};

	ProbeGiCorrectionShaderRD correction_shader;
	RID correction_shader_version;
	PipelineDeferredRD correction_pipelines[CORRECTION_MODE_MAX][2]; // Full and half resolution.

	ProbeGiReferenceShaderRD reference_shader; // Only with hardware ray tracing.
	RID reference_shader_version;
	PipelineDeferredRD reference_pipelines[2]; // Full and half resolution.

	ProbeGiDenoiseShaderRD denoise_shader;
	RID denoise_shader_version;
	PipelineDeferredRD denoise_pipelines[DENOISE_MODE_MAX][2]; // Full and half resolution.

	RandomPCG random;
	bool hardware_supported = false;
	bool sky_use_octmap_array = false;

	RID _update_shadow_maps(Buffers *p_buffers, const RenderDataRD *p_render_data);
	uint32_t _update_lights(Buffers *p_buffers, const RenderDataRD *p_render_data);
	// Finds the light of each pixel, with rays or in the depth buffer and the probes, and removes the noise.
	void _light_screen(Buffers *p_buffers, RID p_depth, RID p_normal_roughness, RID p_ambient, RID p_reflection, RID p_scene_data_ubo, RID p_last_frame, const Size2i &p_size, uint32_t p_view, const Projection &p_projection, const Transform3D &p_cam_transform, bool p_half_resolution);
	void _trace_reference(Buffers *p_buffers, RID p_depth, RID p_normal_roughness, RID p_ambient, RID p_reflection, RID p_scene_data_ubo, const Size2i &p_size, uint32_t p_view, const Projection &p_projection, const Transform3D &p_cam_transform, bool p_half_resolution);
	void _update_scene(Buffers *p_buffers, const LocalVector<Surface> &p_surfaces, float p_exposure_normalization);
	RID _get_materials_set(Buffers *p_buffers, RID p_shader);

public:
	// True if the rays should be traced by the ray tracing hardware.
	bool uses_hardware(RSE::EnvironmentProbeGITracing p_tracing) const;

	Ref<Buffers> create_buffers(uint32_t p_cascade_count);
	// Keep the materials and distance field of a cascade that was just voxelized.
	void store_cascade(Ref<Buffers> p_buffers, Ref<GI::SDFGI> p_sdfgi, uint32_t p_cascade);
	// Trace the rays and update the probes. The surfaces are only needed by the hardware tracing.
	void update(Ref<Buffers> p_buffers, Ref<GI::SDFGI> p_sdfgi, const RenderDataRD *p_render_data, SkyRD::Sky *p_sky, const LocalVector<Surface> &p_surfaces);
	// The last frame is only needed if the buffers use it, and can be invalid if there is none.
	void resolve(Ref<Buffers> p_buffers, RID p_depth, RID p_normal_roughness, RID p_ambient, RID p_reflection, RID p_scene_data_ubo, RID p_last_frame, const Size2i &p_size, uint32_t p_view, const Projection &p_projection, const Transform3D &p_cam_transform, bool p_half_resolution);

	void init(SkyRD *p_sky);
	void free();
};

} // namespace RendererRD
