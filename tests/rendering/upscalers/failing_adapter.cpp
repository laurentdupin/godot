#include "../../../misc/upscalers/common.h"

// Starts, but can't upscale anything. run_failure_test.py builds it.
struct Failing : Context {
	using Context::Context;

	bool init(const UpscaleFrame &, char *message, uint32_t capacity) {
		snprintf(message, capacity, "Always fails");
		return true;
	}

	int record(const UpscaleFrame &) {
		return -1;
	}
};

UPSCALE_EXPORT const UpscaleAPI *godot_upscale_api(uint32_t version, uint32_t size) {
	return get_api<Failing>(version, size);
}
