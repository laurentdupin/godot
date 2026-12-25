#pragma once

#include <stdint.h>

// Fixed-width ABI between the engine and optional SDK adapters. All Vulkan
// handles are borrowed. Record into the supplied command buffer without submitting.
struct UpscaleImage {
	uint64_t image, view;
	uint32_t format, width, height;
};

struct UpscaleFrame {
	uint64_t instance, physical, device, command;
	UpscaleImage color, depth, velocity, output;
	float jitter_x, jitter_y, near_plane, far_plane, fov_y, milliseconds;
	uint32_t reset;
};

struct UpscaleAPI {
	void *(*create)(const UpscaleFrame *, char *, uint32_t);
	// Always writes the output. It's a simple copy of the picture if the result isn't 0.
	int (*record)(void *, const UpscaleFrame *);
	// Waits until the device is idle. Only for contexts that are left at shutdown.
	void (*wait)(void *);
	// The device must have finished what was recorded with the context.
	void (*destroy)(void *);
	// Before the device is destroyed. What takes long to start is kept until then, as contexts are created again for each size.
	void (*shutdown)();
};
using GetUpscaleAPI = const UpscaleAPI *(*)(uint32_t, uint32_t);
constexpr uint32_t UPSCALE_ABI = 3;
