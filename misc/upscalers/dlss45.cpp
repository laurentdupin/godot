#include "common.h"

#include <nvsdk_ngx_helpers_vk.h>

struct Dlss : Context {
	using Context::Context;
	NVSDK_NGX_Parameter *params = nullptr;
	NVSDK_NGX_Handle *feature = nullptr;
	// Starting NGX takes most of a second, so it isn't stopped with the last context.
	inline static VkDevice ngx_device = VK_NULL_HANDLE;
	NVSDK_NGX_DLSS_Create_Params desc = {};

	bool init(const UpscaleFrame &f, char *message, uint32_t capacity) {
		if (gpu.vendorID != 0x10de) {
			snprintf(message, capacity, "DLSS requires an NVIDIA RTX device");
			return false;
		}
		if (!ngx_device) {
			wchar_t data[MAX_PATH] = {};
			if (!GetEnvironmentVariableW(L"LOCALAPPDATA", data, MAX_PATH)) {
				snprintf(message, capacity, "LOCALAPPDATA is not set");
				return false;
			}
			// NGX writes its logs there.
			wcscat_s(data, L"\\Godot");
			CreateDirectoryW(data, nullptr);
			const auto status = NVSDK_NGX_VULKAN_Init_with_ProjectID("52d44625-fcf6-4783-98f2-99d699873df8",
					NVSDK_NGX_ENGINE_TYPE_CUSTOM, "4.8", data, instance, physical, device, vkGetInstanceProcAddr, vkGetDeviceProcAddr);
			if (NVSDK_NGX_FAILED(status)) {
				snprintf(message, capacity, "NGX init failed (0x%x)", status);
				return false;
			}
			ngx_device = device;
		}
		int supported = 0;
		if (NVSDK_NGX_FAILED(NVSDK_NGX_VULKAN_GetCapabilityParameters(&params)) ||
				NVSDK_NGX_FAILED(params->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &supported)) || !supported) {
			snprintf(message, capacity, "NGX reports Super Resolution unavailable");
			return false;
		}
		float scale = float(f.color.width) / f.output.width;
		desc.Feature.InWidth = f.color.width;
		desc.Feature.InHeight = f.color.height;
		desc.Feature.InTargetWidth = f.output.width;
		desc.Feature.InTargetHeight = f.output.height;
		desc.Feature.InPerfQualityValue = scale >= 0.99f ? NVSDK_NGX_PerfQuality_Value_DLAA : scale >= 0.63f ? NVSDK_NGX_PerfQuality_Value_MaxQuality
				: scale >= 0.55f																			 ? NVSDK_NGX_PerfQuality_Value_Balanced
				: scale >= 0.42f																			 ? NVSDK_NGX_PerfQuality_Value_MaxPerf
																											 : NVSDK_NGX_PerfQuality_Value_UltraPerformance;
		desc.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_IsHDR | NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
				NVSDK_NGX_DLSS_Feature_Flags_DepthInverted | NVSDK_NGX_DLSS_Feature_Flags_AutoExposure;
		const unsigned preset = NVSDK_NGX_DLSS_Hint_Render_Preset_M;
		params->Set(NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_DLAA, preset);
		params->Set(NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Quality, preset);
		params->Set(NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Balanced, preset);
		params->Set(NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_Performance, preset);
		params->Set(NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_UltraPerformance, unsigned(NVSDK_NGX_DLSS_Hint_Render_Preset_L));
		snprintf(message, capacity, "NGX DLSS Super Resolution, requested preset %s", scale >= 0.42f ? "M" : "L");
		return true;
	}

	static NVSDK_NGX_Resource_VK resource(const UpscaleImage &i, bool depth = false, bool output = false) {
		return NVSDK_NGX_Create_ImageView_Resource_VK((VkImageView)i.view, (VkImage)i.image, range(depth), VkFormat(i.format), i.width, i.height, output);
	}

	int record(const UpscaleFrame &f) {
		auto cmd = (VkCommandBuffer)f.command;
		if (!feature) {
			auto status = NGX_VULKAN_CREATE_DLSS_EXT1(device, cmd, 1, 1, &feature, params, &desc);
			if (NVSDK_NGX_FAILED(status)) {
				return int(status);
			}
		}
		auto color = resource(f.color);
		auto velocity = resource(f.velocity);
		auto depth = resource(f.depth, true);
		auto output = resource(f.output, false, true);
		NVSDK_NGX_VK_DLSS_Eval_Params p = {};
		p.Feature.pInColor = &color;
		p.Feature.pInOutput = &output;
		p.pInDepth = &depth;
		p.pInMotionVectors = &velocity;
		p.InJitterOffsetX = f.jitter_x;
		p.InJitterOffsetY = f.jitter_y;
		p.InMVScaleX = float(f.color.width);
		p.InMVScaleY = float(f.color.height);
		p.InRenderSubrectDimensions = { f.color.width, f.color.height };
		p.InReset = f.reset;
		auto status = NGX_VULKAN_EVALUATE_DLSS_EXT(cmd, feature, params, &p);
		return NVSDK_NGX_FAILED(status) ? int(status) : 0;
	}

	~Dlss() {
		if (feature) {
			NVSDK_NGX_VULKAN_ReleaseFeature(feature);
		}
		if (params) {
			NVSDK_NGX_VULKAN_DestroyParameters(params);
		}
	}

	static void shutdown() {
		if (ngx_device) {
			NVSDK_NGX_VULKAN_Shutdown1(ngx_device);
			ngx_device = VK_NULL_HANDLE;
		}
	}
};

extern "C" __declspec(dllexport) const UpscaleAPI *godot_upscale_api(uint32_t version, uint32_t size) {
	return get_api<Dlss>(version, size);
}
