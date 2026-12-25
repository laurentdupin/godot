#pragma once

#include "vendor_upscaler_api.h"

#include "core/io/file_access.h"
#include "core/object/callable_mp.h"
#include "core/os/os.h"
#include "core/templates/local_vector.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/rendering_server_enums.h"

namespace RendererRD {

class VendorUpscaler : public RefCounted {
	// GCC and Clang don't accept default values here, because of the static array. It starts with zeros.
	struct Library {
		void *handle;
		const UpscaleAPI *api;
	};
	// Loaded once, until shutdown().
	inline static Library libraries[RSE::VIEWPORT_SCALING_3D_MODE_MAX];
	inline static int contexts = 0;

	// Resizing creates a new context while the device still uses the old one.
	struct Retired {
		const UpscaleAPI *api;
		void *context;
	};
	inline static LocalVector<Retired> retired;

	static void destroy_retired(uint64_t p_context) {
		for (uint32_t i = 0; i < retired.size(); i++) {
			if (uint64_t(retired[i].context) == p_context) {
				retired[i].api->destroy(retired[i].context);
				retired.remove_at(i);
				return;
			}
		}
	}

	enum Support {
		SUPPORT_UNKNOWN,
		SUPPORT_NO,
		SUPPORT_YES,
	};
	inline static Support support[RSE::VIEWPORT_SCALING_3D_MODE_MAX] = {};

	const UpscaleAPI *api = nullptr;
	void *context = nullptr;
	bool failed = false;
	bool drawn = false;
	uint64_t last_frame = 0;
	String provider;
	String reason;

	struct Job {
		Ref<VendorUpscaler> owner;
		UpscaleFrame frame;
	};

	static void record(RDD *p_driver, RDD::CommandBufferID p_command, void *p_data) {
		Job *job = static_cast<Job *>(p_data);
		VendorUpscaler *self = job->owner.ptr();
		job->frame.command = p_driver->get_resource_native_handle(RD::DRIVER_RESOURCE_COMMAND_BUFFER, p_command.id);
		const int status = self->api->record(self->context, &job->frame);
		if (status != 0) {
			self->failed = true;
			ERR_PRINT(vformat("%s dispatch failed (%d). Disabling this upscaler for the viewport.", self->provider, status));
		}
		memdelete(job);
	}

	static UpscaleImage describe(RID p_rid, Size2i p_size) {
		RD *rd = RD::get_singleton();
		return { rd->get_driver_resource(RD::DRIVER_RESOURCE_TEXTURE, p_rid),
			rd->get_driver_resource(RD::DRIVER_RESOURCE_TEXTURE_VIEW, p_rid),
			uint32_t(rd->get_driver_resource(RD::DRIVER_RESOURCE_TEXTURE_DATA_FORMAT, p_rid)),
			uint32_t(p_size.x), uint32_t(p_size.y) };
	}

	static UpscaleFrame get_device_frame() {
		RD *rd = RD::get_singleton();
		UpscaleFrame frame = {};
		frame.instance = rd->get_driver_resource(RD::DRIVER_RESOURCE_TOPMOST_OBJECT);
		frame.physical = rd->get_driver_resource(RD::DRIVER_RESOURCE_PHYSICAL_DEVICE);
		frame.device = rd->get_driver_resource(RD::DRIVER_RESOURCE_LOGICAL_DEVICE);
		return frame;
	}

	void initialize(RSE::ViewportScaling3DMode p_mode, const UpscaleFrame &p_frame) {
		load(p_mode, p_frame);
		// One that worked can still fail later, such as without enough memory.
		if (context || support[p_mode] == SUPPORT_UNKNOWN) {
			support[p_mode] = context ? SUPPORT_YES : SUPPORT_NO;
		}
	}

	void load(RSE::ViewportScaling3DMode p_mode, const UpscaleFrame &p_frame) {
		provider = p_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR4 ? "fsr4" : (p_mode == RSE::VIEWPORT_SCALING_3D_MODE_DLSS45 ? "dlss45" : "xess");
		OS *os = OS::get_singleton();
#ifdef WINDOWS_ENABLED
		const String name = "godot_" + provider + "_vk.dll";
#else
		const String name = "libgodot_" + provider + "_vk.so";
#endif
		String path = os->get_executable_path().get_base_dir().path_join(name);
		if (os->get_current_rendering_driver_name() != "vulkan") {
			reason = "It requires Vulkan";
			return;
		}
		Library &library = libraries[p_mode];
		if (!library.handle) {
			if (find_library && !FileAccess::exists(path)) {
				const String found = find_library(name);
				path = found.is_empty() ? path : found;
			}
			// The libraries that it needs are beside it.
			OS::GDExtensionData data;
			data.also_set_library_path = true;
			if (!FileAccess::exists(path) || os->open_dynamic_library(path, library.handle, &data) != OK) {
				reason = "Can't load " + path;
#ifndef TOOLS_ENABLED
				reason += ". The Export Upscalers option of the export preset can include it";
#endif
				return;
			}
			void *symbol = nullptr;
			if (os->get_dynamic_library_symbol_handle(library.handle, "godot_upscale_api", symbol, true) == OK) {
				library.api = reinterpret_cast<GetUpscaleAPI>(symbol)(UPSCALE_ABI, sizeof(UpscaleFrame));
			}
		}
		api = library.api;
		if (api) {
			char message[512] = {};
			context = api->create(&p_frame, message, sizeof(message));
			contexts += context != nullptr;
			reason = String::utf8(message);
			print_verbose(vformat("Upscaler %s: %s", provider, reason));
		} else {
			reason = "It isn't an upscaler for this version of the engine: " + path;
		}
	}

	// Buffers are created again each time the size changes, so this would be repeated a lot.
	static void warn_once(RSE::ViewportScaling3DMode p_mode, const String &p_message) {
		static uint32_t warned = 0;
		if (!(warned & (1 << p_mode))) {
			warned |= 1 << p_mode;
			WARN_PRINT(p_message);
		}
	}

public:
	// Lets the editor provide the libraries that it holds. Returns the path, or an empty string.
	static inline String (*find_library)(const String &p_name) = nullptr;

	~VendorUpscaler() {
		if (context) {
			contexts--;
			if (!drawn) {
				api->destroy(context);
				return;
			}
			retired.push_back({ api, context });
			RD::get_singleton()->external_resource_defer_release(callable_mp_static(&VendorUpscaler::destroy_retired).bind(uint64_t(context)));
		}
	}

	// Starts it for a moment the first time, unless it is or was in use.
	static bool is_supported(RSE::ViewportScaling3DMode p_mode) {
		if (support[p_mode] == SUPPORT_UNKNOWN) {
			UpscaleFrame frame = get_device_frame();
			frame.color.width = 960;
			frame.color.height = 540;
			frame.output.width = 1920;
			frame.output.height = 1080;
			Ref<VendorUpscaler> upscaler;
			upscaler.instantiate();
			upscaler->initialize(p_mode, frame);
		}
		return support[p_mode] == SUPPORT_YES;
	}

	// Once there are no upscalers left, before the device is destroyed.
	static void shutdown() {
		ERR_FAIL_COND_MSG(contexts != 0, "Upscalers are still in use.");
		if (!retired.is_empty()) {
			retired[0].api->wait(retired[0].context);
			for (const Retired &old : retired) {
				old.api->destroy(old.context);
			}
			retired.clear();
		}
		for (Library &library : libraries) {
			if (library.api) {
				library.api->shutdown();
			}
			if (library.handle) {
				OS::get_singleton()->close_dynamic_library(library.handle);
			}
			library = Library();
		}
	}

	// Returns false if it's not available on this device.
	bool upscale(RSE::ViewportScaling3DMode p_mode, RID p_color, RID p_depth, RID p_velocity, RID p_output, Size2i p_input, Size2i p_target, Vector2 p_jitter, float p_near, float p_far, float p_fovy, float p_delta, uint64_t p_frame, bool p_reset) {
		if (failed) {
			return false;
		}
		RD *rd = RD::get_singleton();
		UpscaleFrame frame = get_device_frame();
		frame.color = describe(p_color, p_input);
		frame.depth = describe(p_depth, p_input);
		frame.velocity = describe(p_velocity, p_input);
		frame.output = describe(p_output, p_target);
		frame.near_plane = p_near;
		frame.far_plane = p_far;
		frame.fov_y = p_fovy;
		frame.jitter_x = p_jitter.x;
		frame.jitter_y = p_jitter.y;
		frame.milliseconds = p_delta * 1000.0f;
		frame.reset = !context || p_reset || last_frame + 1 != p_frame;
		last_frame = p_frame;
		if (!context) {
			initialize(p_mode, frame);
			if (!context) {
				failed = true;
				warn_once(p_mode, vformat("The %s upscaler is not available. Falling back to FSR 2 scaling. %s.", provider, reason));
				return false;
			}
		}

		RD::CallbackResource resources[] = {
			{ p_color, RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_TEXTURE_SAMPLE },
			{ p_depth, RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_TEXTURE_SAMPLE },
			{ p_velocity, RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_TEXTURE_SAMPLE },
			{ p_output, RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE },
		};
		Job *job = memnew(Job);
		job->owner = Ref<VendorUpscaler>(this);
		job->frame = frame;
		if (rd->driver_callback_add(record, job, VectorView<RD::CallbackResource>(resources, 4)) != OK) {
			memdelete(job);
			return false;
		}
		drawn = true;
		return true;
	}
};
} // namespace RendererRD
