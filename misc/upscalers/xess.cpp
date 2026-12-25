#include "common.h"

#include <xess/xess_vk.h>

struct XeSS : Context {
	using Context::Context;
	xess_context_handle_t context = nullptr;

	bool init(const UpscaleFrame &f, char *message, uint32_t capacity) {
		uint32_t count = 0;
		const char *const *extensions = nullptr;
		auto status = xessVKGetRequiredDeviceExtensions(instance, physical, &count, &extensions);
		if (status >= 0 && gpu.apiVersion >= VK_API_VERSION_1_3) {
			status = xessVKCreateContext(instance, physical, device, &context);
		}
		if (!context || status < 0) {
			snprintf(message, capacity, "XeSS device unsupported (%d)", status);
			return false;
		}
		float scale = float(f.color.width) / f.output.width;
		xess_vk_init_params_t params = {};
		params.outputResolution = { f.output.width, f.output.height };
		params.qualitySetting = scale >= 0.9f ? XESS_QUALITY_SETTING_AA : scale >= 0.72f ? XESS_QUALITY_SETTING_ULTRA_QUALITY_PLUS
				: scale >= 0.61f														 ? XESS_QUALITY_SETTING_ULTRA_QUALITY
				: scale >= 0.54f														 ? XESS_QUALITY_SETTING_QUALITY
				: scale >= 0.47f														 ? XESS_QUALITY_SETTING_BALANCED
				: scale >= 0.38f														 ? XESS_QUALITY_SETTING_PERFORMANCE
																						 : XESS_QUALITY_SETTING_ULTRA_PERFORMANCE;
		params.initFlags = XESS_INIT_FLAG_INVERTED_DEPTH | XESS_INIT_FLAG_ENABLE_AUTOEXPOSURE;
		status = xessVKInit(context, &params);
		if (status >= 0) {
			status = xessSetVelocityScale(context, float(f.color.width), float(f.color.height));
		}
		snprintf(message, capacity, "XeSS Vulkan init status %d", status);
		return status >= 0;
	}

	static xess_vk_image_view_info resource(const UpscaleImage &i, bool depth = false) {
		return { (VkImageView)i.view, (VkImage)i.image, range(depth), VkFormat(i.format), i.width, i.height };
	}

	int record(const UpscaleFrame &f) {
		xess_vk_execute_params_t p = {};
		p.colorTexture = resource(f.color);
		p.depthTexture = resource(f.depth, true);
		p.velocityTexture = resource(f.velocity);
		p.outputTexture = resource(f.output);
		p.inputWidth = f.color.width;
		p.inputHeight = f.color.height;
		p.jitterOffsetX = f.jitter_x;
		p.jitterOffsetY = f.jitter_y;
		p.resetHistory = f.reset;
		p.exposureScale = 1.0f;
		auto status = xessVKExecute(context, (VkCommandBuffer)f.command, &p);
		return status < 0 ? status : 0;
	}

	~XeSS() {
		if (context) {
			xessDestroyContext(context);
		}
	}
};

extern "C" __declspec(dllexport) const UpscaleAPI *godot_upscale_api(uint32_t version, uint32_t size) {
	return get_api<XeSS>(version, size);
}
