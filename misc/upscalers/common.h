#pragma once

#include "../../servers/rendering/renderer_rd/effects/vendor_upscaler_api.h"

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define UPSCALE_EXPORT extern "C" __declspec(dllexport)
#else
#include <dlfcn.h>
#define UPSCALE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

// The engine has already loaded Vulkan, so no import library is needed.
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <cstdio>
#include <filesystem>
#include <memory>

inline PFN_vkGetInstanceProcAddr get_vulkan_loader() {
#ifdef _WIN32
	HMODULE library = GetModuleHandleW(L"vulkan-1.dll");
	return library ? (PFN_vkGetInstanceProcAddr)GetProcAddress(library, "vkGetInstanceProcAddr") : nullptr;
#else
	void *library = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		return nullptr;
	}
	auto function = (PFN_vkGetInstanceProcAddr)dlsym(library, "vkGetInstanceProcAddr");
	dlclose(library); // The engine keeps it loaded.
	return function;
#endif
}

// The files of the SDK are beside the adapter, which isn't always beside the executable.
inline std::filesystem::path get_adapter_folder() {
	static const char anchor = 0;
#ifdef _WIN32
	HMODULE self = nullptr;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&anchor, &self);
	wchar_t path[32768] = {};
	GetModuleFileNameW(self, path, 32768);
	return std::filesystem::path(path).parent_path();
#else
	Dl_info info = {};
	dladdr(&anchor, &info);
	return std::filesystem::absolute(info.dli_fname ? info.dli_fname : "").parent_path();
#endif
}

// Build each SDK as an independent adapter. The editor loads only the selected one.
struct Context {
	VkDevice device;
	VkPhysicalDevice physical;
	VkInstance instance;
	VkPhysicalDeviceProperties gpu = {};
	PFN_vkGetInstanceProcAddr get_instance_proc = get_vulkan_loader();
	PFN_vkGetDeviceProcAddr get_device_proc = nullptr;

	static void shutdown() {}

	explicit Context(const UpscaleFrame &frame) :
			device((VkDevice)frame.device), physical((VkPhysicalDevice)frame.physical), instance((VkInstance)frame.instance) {
		if (!get_instance_proc) {
			return; // Without a vendor, every adapter reports that it is not supported.
		}
		get_device_proc = (PFN_vkGetDeviceProcAddr)get_instance_proc(instance, "vkGetDeviceProcAddr");
		((PFN_vkGetPhysicalDeviceProperties)get_instance_proc(instance, "vkGetPhysicalDeviceProperties"))(physical, &gpu);
	}

	void wait_idle() const {
		((PFN_vkDeviceWaitIdle)get_device_proc(device, "vkDeviceWaitIdle"))(device);
	}
};

// Shows the picture without the upscaler, and leaves both images in the layouts that the engine gave them.
inline void copy_picture(const Context &ctx, const UpscaleFrame &frame) {
	auto barrier = (PFN_vkCmdPipelineBarrier)ctx.get_device_proc(ctx.device, "vkCmdPipelineBarrier");
	auto blit = (PFN_vkCmdBlitImage)ctx.get_device_proc(ctx.device, "vkCmdBlitImage");
	const auto command = (VkCommandBuffer)frame.command;
	const VkAccessFlags any = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
	VkImageMemoryBarrier images[2] = {};
	for (VkImageMemoryBarrier &image : images) {
		image.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
		image.srcAccessMask = any;
		image.srcQueueFamilyIndex = image.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		image.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
	}
	images[0].image = (VkImage)frame.color.image;
	images[0].oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	images[0].newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
	images[0].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
	images[1].image = (VkImage)frame.output.image;
	images[1].oldLayout = images[1].newLayout = VK_IMAGE_LAYOUT_GENERAL;
	images[1].dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier(command, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 2, images);

	VkImageBlit region = {};
	region.srcSubresource = region.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
	region.srcOffsets[1] = { int32_t(frame.color.width), int32_t(frame.color.height), 1 };
	region.dstOffsets[1] = { int32_t(frame.output.width), int32_t(frame.output.height), 1 };
	blit(command, images[0].image, images[0].newLayout, images[1].image, images[1].newLayout, 1, &region, VK_FILTER_LINEAR);

	images[0].oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
	images[0].newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	images[0].srcAccessMask = 0;
	images[1].srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	images[0].dstAccessMask = images[1].dstAccessMask = any;
	barrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 2, images);
}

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
			auto *provider = static_cast<Provider *>(ctx);
			const int status = provider->record(*frame);
			if (status != 0) {
				copy_picture(*provider, *frame);
			}
			return status;
		},
		[](void *ctx) {
			static_cast<Provider *>(ctx)->wait_idle();
		},
		[](void *ctx) {
			delete static_cast<Provider *>(ctx);
		},
		[]() {
			Provider::shutdown();
		}
	};
	return version == UPSCALE_ABI && size == sizeof(UpscaleFrame) ? &api : nullptr;
}
