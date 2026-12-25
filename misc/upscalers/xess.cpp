#include "common.h"

#include <xess/xess_vk.h>

#include <algorithm>
#include <cstring>

struct XeSS : Context {
	using Context::Context;
	xess_context_handle_t context = nullptr;

	// Another version of XeSS may need more than what the engine enables, in
	// RenderingDeviceDriverVulkan::_initialize_device(). Returns what that is, or nullptr.
	const char *find_missing_requirement(uint32_t extension_count, const char *const *extensions) {
		for (uint32_t i = 0; i < extension_count; i++) {
			if (strcmp(extensions[i], VK_EXT_MUTABLE_DESCRIPTOR_TYPE_EXTENSION_NAME) != 0) {
				return extensions[i];
			}
		}
		void *features = nullptr;
		if (xessVKGetRequiredDeviceFeatures(instance, physical, &features) < 0) {
			return "unknown features";
		}
		// Whether there's anything from the first to the last feature apart from those that the engine enables.
		auto has_more = [](auto structure, auto first, auto last, auto... enabled) {
			((structure.*enabled = VK_FALSE), ...);
			return std::any_of(&(structure.*first), &(structure.*last) + 1, [](VkBool32 value) { return value != VK_FALSE; });
		};
		for (auto *item = (VkBaseOutStructure *)features; item; item = item->pNext) {
			switch (item->sType) {
				case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2: {
					using Features = VkPhysicalDeviceFeatures;
					if (has_more(((VkPhysicalDeviceFeatures2 *)item)->features, &Features::robustBufferAccess, &Features::inheritedQueries, &Features::shaderStorageImageWriteWithoutFormat)) {
						return "other core features";
					}
				} break;
				case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MUTABLE_DESCRIPTOR_TYPE_FEATURES_EXT: {
				} break;
				case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES: {
					using Features = VkPhysicalDeviceVulkan12Features;
					if (has_more(*(Features *)item, &Features::samplerMirrorClampToEdge, &Features::subgroupBroadcastDynamicId, &Features::shaderInt8, &Features::scalarBlockLayout)) {
						return "other Vulkan 1.2 features";
					}
				} break;
				case VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES: {
					using Features = VkPhysicalDeviceVulkan13Features;
					if (has_more(*(Features *)item, &Features::robustImageAccess, &Features::maintenance4, &Features::shaderIntegerDotProduct)) {
						return "other Vulkan 1.3 features";
					}
				} break;
				default: {
					return "other features";
				}
			}
		}
		return nullptr;
	}

	bool init(const UpscaleFrame &f, char *message, uint32_t capacity) {
		uint32_t count = 0;
		const char *const *extensions = nullptr;
		auto status = xessVKGetRequiredDeviceExtensions(instance, physical, &count, &extensions);
		if (status >= 0) {
			if (const char *missing = find_missing_requirement(count, extensions)) {
				snprintf(message, capacity, "XeSS requires %s, which the engine doesn't enable", missing);
				return false;
			}
		}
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

UPSCALE_EXPORT const UpscaleAPI *godot_upscale_api(uint32_t version, uint32_t size) {
	return get_api<XeSS>(version, size);
}
