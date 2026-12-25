#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "../../servers/rendering/renderer_rd/effects/vendor_upscaler_api.h"

#include <windows.h>

#include <vulkan/vulkan.h>

#include <cstdio>
#include <memory>

// Build each SDK as an independent adapter. The editor loads only the selected one.
struct Context {
	VkDevice device;
	VkPhysicalDevice physical;
	VkInstance instance;
	VkPhysicalDeviceProperties gpu = {};

	static void shutdown() {}

	explicit Context(const UpscaleFrame &frame) :
			device((VkDevice)frame.device), physical((VkPhysicalDevice)frame.physical), instance((VkInstance)frame.instance) {
		vkGetPhysicalDeviceProperties(physical, &gpu);
	}
};

inline VkImageSubresourceRange range(bool depth) {
	return { VkImageAspectFlags(depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT), 0, 1, 0, 1 };
}

template <class Provider>
const UpscaleAPI *get_api(uint32_t version, uint32_t size) {
	static const UpscaleAPI api = {
		[](const UpscaleFrame *frame, char *message, uint32_t capacity) -> void * {
			auto ctx = std::make_unique<Provider>(*frame);
			if (!ctx->init(*frame, message, capacity)) {
				return nullptr;
			}
			return ctx.release();
		},
		[](void *ctx, const UpscaleFrame *frame) -> int {
			return static_cast<Provider *>(ctx)->record(*frame);
		},
		[](void *ctx) {
			auto *provider = static_cast<Provider *>(ctx);
			// A resize can retire resources still referenced by earlier submissions.
			vkDeviceWaitIdle(provider->device);
			delete provider;
		},
		[]() {
			Provider::shutdown();
		}
	};
	return version == UPSCALE_ABI && size == sizeof(UpscaleFrame) ? &api : nullptr;
}
