#include "common.h"

#include <api/include/ffx_api_loader.h>
#include <api/include/vk/ffx_api_vk.h>
#include <upscalers/include/ffx_upscale.h>

struct Fsr : Context {
	using Context::Context;
	HMODULE loader = nullptr;
	HMODULE upscaler = nullptr;
	ffxFunctions api = {};
	ffxContext context = nullptr;
	ffxCreateBackendVKDesc backend = {};
	ffxCreateContextDescUpscaleVersion version = {};
	ffxCreateContextDescUpscale desc = {};

	bool init(const UpscaleFrame &f, char *message, uint32_t capacity) {
		if (gpu.vendorID != 0x1002) {
			snprintf(message, capacity, "FSR 4 requires a supported AMD device");
			return false;
		}
		const std::filesystem::path folder = get_adapter_folder();
		const DWORD search = LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32;
		// The loader looks for this one by name, which finds it if it's already loaded.
		upscaler = LoadLibraryExW((folder / L"amd_fidelityfx_upscaler_vk.dll").c_str(), nullptr, search);
		loader = LoadLibraryExW((folder / L"amd_fidelityfx_loader_vk.dll").c_str(), nullptr, search);
		if (!loader) {
			snprintf(message, capacity, "Missing AMD Vulkan loader (%lu)", GetLastError());
			return false;
		}
		ffxLoadFunctions(&api, loader);
		if (!api.CreateContext || !api.Dispatch || !api.Query || !api.DestroyContext) {
			snprintf(message, capacity, "The AMD Vulkan loader lacks some functions");
			return false;
		}
		version.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION;
		version.version = FFX_UPSCALER_VERSION;
		backend.header = { FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK, &version.header };
		backend.deviceContext = { device, physical, get_device_proc };
		desc.header = { FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE, &backend.header };
		desc.flags = FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE | FFX_UPSCALE_ENABLE_DEPTH_INVERTED | FFX_UPSCALE_ENABLE_AUTO_EXPOSURE;
		desc.maxRenderSize = { f.color.width, f.color.height };
		desc.maxUpscaleSize = { f.output.width, f.output.height };
		auto status = api.CreateContext(&context, &desc.header, nullptr);
		if (status != 0) {
			snprintf(message, capacity, "AMD create error %u", status);
			return false;
		}
		ffxQueryGetProviderVersion provider = {};
		provider.header.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION;
		status = api.Query(&context, &provider.header);
		snprintf(message, capacity, "AMD provider %s (0x%llx)", provider.versionName ? provider.versionName : "unknown", provider.versionId);
		return status == 0 && provider.versionName && strstr(provider.versionName, "4.") != nullptr;
	}

	static FfxApiResource resource(const UpscaleImage &i, bool writable = false) {
		VkImageCreateInfo ci = {};
		ci.imageType = VK_IMAGE_TYPE_2D;
		ci.format = VkFormat(i.format);
		ci.extent = { i.width, i.height, 1 };
		ci.mipLevels = ci.arrayLayers = 1;
		ci.samples = VK_SAMPLE_COUNT_1_BIT;
		ci.usage = writable ? VK_IMAGE_USAGE_STORAGE_BIT : VK_IMAGE_USAGE_SAMPLED_BIT;
		return ffxApiGetResourceVK((void *)i.image, ffxApiGetImageResourceDescriptionVK((VkImage)i.image, ci, 0),
				writable ? FFX_API_RESOURCE_STATE_UNORDERED_ACCESS : FFX_API_RESOURCE_STATE_COMPUTE_READ);
	}

	int record(const UpscaleFrame &f) {
		ffxDispatchDescUpscale d = {};
		d.header.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE;
		d.commandList = (void *)f.command;
		d.color = resource(f.color);
		d.depth = resource(f.depth);
		d.motionVectors = resource(f.velocity);
		d.output = resource(f.output, true);
		d.jitterOffset = { f.jitter_x, f.jitter_y };
		d.motionVectorScale = { float(f.color.width), float(f.color.height) };
		d.renderSize = desc.maxRenderSize;
		d.upscaleSize = desc.maxUpscaleSize;
		d.frameTimeDelta = f.milliseconds;
		d.preExposure = 1.0f;
		d.reset = f.reset != 0;
		d.cameraNear = f.near_plane;
		d.cameraFar = f.far_plane;
		d.cameraFovAngleVertical = f.fov_y;
		d.viewSpaceToMetersFactor = 1.0f;
		return api.Dispatch(&context, &d.header);
	}

	~Fsr() {
		if (context) {
			api.DestroyContext(&context, nullptr);
		}
		if (loader) {
			FreeLibrary(loader);
		}
		if (upscaler) {
			FreeLibrary(upscaler);
		}
	}
};

UPSCALE_EXPORT const UpscaleAPI *godot_upscale_api(uint32_t version, uint32_t size) {
	return get_api<Fsr>(version, size);
}
