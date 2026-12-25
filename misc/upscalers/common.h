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
	return library ? (PFN_vkGetInstanceProcAddr)dlsym(library, "vkGetInstanceProcAddr") : nullptr;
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
			provider->wait_idle();
			delete provider;
		},
		[]() {
			Provider::shutdown();
		}
	};
	return version == UPSCALE_ABI && size == sizeof(UpscaleFrame) ? &api : nullptr;
}
