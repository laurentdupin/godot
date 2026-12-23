#include "core/config/project_settings.h"
/**************************************************************************/
/*  html_surface_hcsr_newest_backend.cpp                                  */
/**************************************************************************/

#include "html_surface_hcsr_newest_backend.h"

#include "hcsr_newest_performance_monitor.h"
#include "hcsr_newest_scene_renderer.h"
#include "hcsr_newest_text.h"
#include "hcsr_newest_backdrop.h"
#include "hcsr_newest_canvas_input_probe.h"

#include "../bridge/html_asset_provider.h"
#include "core/core_bind.h"
#include "core/io/file_access.h"
#include "core/math/math_funcs.h"
#include "core/object/callable_mp.h"
#include "core/os/os.h"
#include "core/string/regex.h"
#include "core/templates/hash_set.h"
#include "servers/rendering/rendering_device.h"
#include "servers/display/display_server.h"
#ifdef WINDOWS_ENABLED
#include <windows.h>
#endif
#include "servers/rendering/rendering_server.h"

// A presentation target has no scene, font service or raster cache of its own.
// The owning State serializes access and retires targets on the render thread.
struct HCSRNewestPresentationOutput {
	bool mipmaps = false;
	RID mipmapped_texture;
	Ref<HTMLTexture2D> texture;
	Size2i physical_size = Size2i(512, 512);
	RID rd_texture;
	RID canvas_texture;
	uint64_t active_generation = 0;
	bool closing = false;
};

class HCSRCanvasPreparation : public CanvasRenderTargetPreparation {
	HTMLSurfaceHCSRNewestBackend::State *state;
public:
	explicit HCSRCanvasPreparation(HTMLSurfaceHCSRNewestBackend::State *p_state) : state(p_state) {}
	// Both operations execute on the render thread; queued items retain this
	// adapter, but teardown detaches its borrowed owner before destroying it.
	void disconnect() { state = nullptr; }
	void prepare(const Input &p_input) override {
		if (state) HTMLSurfaceHCSRNewestBackend::_prepare_canvas_on_render_thread((uint64_t)(uintptr_t)state, p_input);
	}
};

struct HTMLSurfaceHCSRNewestBackend::State : HCSRNewestPresentationOutput {
	mutable Mutex mutex;
	Ref<HCSRCanvasInputProbe> canvas_input_probe;
	Ref<HCSRCanvasPreparation> canvas_preparation;
	bool canvas_enabled = false, canvas_required = false;
	bool main_suspended = false;
	uint64_t canvas_recordings = 0;
	double canvas_record_ms = 0;
	HCSRNewestRasterResources raster_resources;
    Vector<uint8_t> borrowed_image_pixels;
	CharString borrowed_stylesheet_css, borrowed_stylesheet_name, borrowed_stylesheet_base;
	HCSRNewestSceneRenderer scene_renderer{raster_resources};
	HCSRNewestText text;
	HCSRNewestBackdrop backdrop;
	HTMLGPUBackdropFrame prepared_backdrop;
	HTMLGPUBackdropFrame active_backdrop;
	bool text_enabled = OS::get_singleton()->get_environment("HCSR_DISABLE_TEXT") != "1";
	Dictionary image_atlas_statistics;
	// Output states own only presentation resources; source, scene and layout stay on this owner.
	HashMap<uint64_t, HCSRNewestPresentationOutput *> outputs;
	uint64_t next_output_id = 1;
	HTMLSurfaceHCSRNewestRenderer renderer = HTML_SURFACE_HCSR_NEWEST_CPU;
	hcsr_runtime_t runtime = 0;
    uint64_t color_environment_poll_msec=0;
    hcsr_environment_t environment_inputs={};
	HashSet<uint64_t> preloads;
	hcsr_source_t source = 0;
	hcsr_scene_t scene = 0;
	struct PendingMutation {
		hcsr_mutation_t mutation;
		CharString id;
		CharString name;
		CharString value;
	};
	struct PendingMutationBatch {
		Vector<PendingMutation> mutations;
		uint64_t preload = 0;
	};
	Vector<PendingMutationBatch> pending_mutations;
	hcsr_draw_packet_t pending_packet = 0;
	hcsr_scene_profile_t profile = {};
	Ref<HTMLDocument> document;
	Size2i logical_size = Size2i(512, 512);
	float device_scale = 1.0f;
	Color background = Color(0, 0, 0, 1);
	Color placeholder = Color(0, 0, 0, 1);
	HTMLFrameMetadata metadata;
	bool document_dirty = true;
	bool render_pending = false;
	bool presentation_changed = false;
	bool needs_another_frame = false;
	uint64_t queued_generation = 0;
	// Each scene counts from one. Generations seen by callers continue across
	// replaced documents, so a new page never looks older than the previous one.
	uint64_t generation_base = 0;
	struct PreparedFrame {
		uint64_t host_frame = 0;
		uint64_t generation_base = 0;
		double time_seconds = 0.0;
		Size2i physical_size;
		Color background;
		bool canvas_enabled = false;
	} prepared;
	uint64_t preparation_count = 0;
	uint64_t recorded_count = 0;
	uint64_t gpu_recorded_count = 0;
	uint64_t synchronization_failures = 0;
	uint64_t recoverable_render_failures = 0;
	String last_render_failure;
	bool injected_render_failure = false;
	double preparation_milliseconds = 0.0;
	double maximum_preparation_milliseconds = 0.0;
	uint64_t input_queued_usec = 0;
	bool terminal = false;
	bool terminal_recoverable_on_document_change = false;
	String terminal_reason;
	String last_mutation_rejection;
	uint64_t mutation_rejected_frames = 0;
};

namespace {
template <typename T>
static void initialize_abi(T &r_value) {
	memset(&r_value, 0, sizeof(T));
	r_value.struct_size = sizeof(T);
}

static void set_terminal(HTMLSurfaceHCSRNewestBackend::State *p_state, const String &p_reason, bool p_recoverable_on_document_change = false) {
	p_state->terminal = true;
	p_state->terminal_recoverable_on_document_change = p_recoverable_on_document_change;
	p_state->terminal_reason = p_reason;
	if (p_recoverable_on_document_change) {
		// An Inspector text edit can temporarily name a file that does not exist.
		// Consume that request and wait for the next document change instead of
		// keeping the view's frame scheduler awake.
		p_state->document_dirty = false;
		p_state->needs_another_frame = false;
	}
	ERR_PRINT(p_reason);
}

static hcsr_utf8_t utf8_view(const CharString &p_value) {
	hcsr_utf8_t result = {};
	result.data = p_value.get_data();
	result.length = p_value.length();
	return result;
}

static String html_attribute(const String &p_attributes, const String &p_name) {
	const String pattern = "(?i)(?:^|\\s)" + p_name + "\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^\\s\"'=<>`]+))";
	Ref<RegEx> expression = RegEx::create_from_string(pattern, false);
	if (expression.is_null()) return String();
	Ref<RegExMatch> match = expression->search(p_attributes);
	if (match.is_null()) return String();
	for (int group = 1; group <= 3; group++) {
		if (match->get_start(group) >= 0) return match->get_string(group);
	}
	return String();
}

static Error append_document_stylesheets(const Ref<HTMLDocument> &p_document, const String &p_html,
		Vector<CharString> &r_stylesheets, Vector<CharString> &r_stylesheet_bases, const String &p_embedded_base,
		HashSet<String> &r_linked_stylesheet_paths, String &r_error, HCSRNewestText *text) {
	Ref<RegEx> sources = RegEx::create_from_string(
			"(?is)<style\\b[^>]*>(.*?)</style\\s*>|<link\\b([^>]*)>", false);
	if (sources.is_null()) return ERR_BUG;
	const TypedArray<RegExMatch> matches = sources->search_all(p_html);
	for (int index = 0; index < matches.size(); index++) {
		const Ref<RegExMatch> match = matches[index];
		if (match->get_start(1) >= 0) {
			r_stylesheets.push_back(match->get_string(1).utf8());
			r_stylesheet_bases.push_back(p_embedded_base.utf8());
			continue;
		}
		const String attributes = match->get_string(2);
		const PackedStringArray relations = html_attribute(attributes, "rel").split(" ", false);
		bool is_stylesheet = false;
		for (const String &relation : relations) {
			if (relation.nocasecmp_to("stylesheet") == 0) {
				is_stylesheet = true;
				break;
			}
		}
		const String href = html_attribute(attributes, "href");
		if (!is_stylesheet || href.is_empty()) continue;
		HTMLAssetResource asset;
		if (HTMLGodotAssetProvider::load_asset(p_document, href, asset, &r_error) != OK) return ERR_CANT_OPEN;
		r_stylesheets.push_back(String::utf8((const char *)asset.bytes.ptr(), asset.bytes.size()).utf8());
		r_stylesheet_bases.push_back(asset.path.get_base_dir().utf8());
		r_linked_stylesheet_paths.insert(asset.path);
        if (text) text->add_stylesheet(String::utf8((const char *)asset.bytes.ptr(), asset.bytes.size()), asset.path.get_base_dir());
	}
	return OK;
}

static int32_t resolve_stylesheet(void *p_user, const hcsr_utf8_t *p_uri,
        const hcsr_utf8_t *p_base, hcsr_stylesheet_text_t *r_output) {
    auto *owner = static_cast<HTMLSurfaceHCSRNewestBackend::State *>(p_user);
    const String uri = String::utf8(p_uri->data, p_uri->length);
    const String base = String::utf8(p_base->data, p_base->length);
    String css, name, resolved_base;
    if (uri.begins_with("data:")) {
        const int comma = uri.find(",");
        if (comma < 0) return 0;
        const String metadata = uri.substr(0, comma);
        const String payload = uri.substr(comma + 1);
        if (metadata.to_lower().contains(";base64")) {
            const Vector<uint8_t> bytes = CoreBind::Marshalls::get_singleton()->base64_to_raw(payload);
            css = String::utf8(reinterpret_cast<const char *>(bytes.ptr()), bytes.size());
        } else {
            css = payload.uri_decode();
        }
        name = uri;
        resolved_base = base;
    } else {
        String path = uri;
        if (!base.is_empty() && !uri.contains("://") && !uri.is_absolute_path() && !uri.begins_with("//")) {
            path = base.path_join(uri).simplify_path();
        }
        HTMLAssetResource asset;
        String error;
        if (HTMLGodotAssetProvider::load_asset(owner->document, path, asset, &error) != OK) return 0;
        css = String::utf8(reinterpret_cast<const char *>(asset.bytes.ptr()), asset.bytes.size());
        name = asset.path;
        resolved_base = asset.path.get_base_dir();
    }
    // Font registration remains a host resource service, separate from cascade
    // evaluation. Imports are read before the scene requests any glyph shaping.
    if (owner->text_enabled) owner->text.add_stylesheet(css, resolved_base);
    owner->borrowed_stylesheet_css = css.utf8();
    owner->borrowed_stylesheet_name = name.utf8();
    owner->borrowed_stylesheet_base = resolved_base.utf8();
    initialize_abi(*r_output);
    r_output->css = utf8_view(owner->borrowed_stylesheet_css);
    r_output->name = utf8_view(owner->borrowed_stylesheet_name);
    r_output->base_path = utf8_view(owner->borrowed_stylesheet_base);
    return 1;
}

static String scene_error(HTMLSurfaceHCSRNewestBackend::State *p_state, const String &p_fallback) {
	const size_t required = hcsr_last_error(p_state->runtime, nullptr, 0);
	if (required <= 1) {
		return p_fallback;
	}
	Vector<char> bytes;
	bytes.resize(required);
	hcsr_last_error(p_state->runtime, bytes.ptrw(), bytes.size());
	const String message = String::utf8(bytes.ptr());
	return message.is_empty() ? p_fallback : message;
}

static uint32_t input_modifiers(int p_modifiers) {
	uint32_t result = 0;
	if (p_modifiers & HTML_SURFACE_INPUT_MODIFIER_SHIFT) result |= HCSR_INPUT_SHIFT;
	if (p_modifiers & HTML_SURFACE_INPUT_MODIFIER_CONTROL) result |= HCSR_INPUT_CONTROL;
	if (p_modifiers & HTML_SURFACE_INPUT_MODIFIER_ALT) result |= HCSR_INPUT_ALT;
	if (p_modifiers & HTML_SURFACE_INPUT_MODIFIER_META) result |= HCSR_INPUT_META;
	return result;
}

static uint32_t pointer_buttons(int p_modifiers) {
	uint32_t result = 0;
	if (p_modifiers & HTML_SURFACE_INPUT_MODIFIER_LEFT_BUTTON_DOWN) result |= HCSR_POINTER_BUTTONS_PRIMARY;
	if (p_modifiers & HTML_SURFACE_INPUT_MODIFIER_RIGHT_BUTTON_DOWN) result |= HCSR_POINTER_BUTTONS_SECONDARY;
	if (p_modifiers & HTML_SURFACE_INPUT_MODIFIER_MIDDLE_BUTTON_DOWN) result |= HCSR_POINTER_BUTTONS_AUXILIARY;
	return result;
}

static uint32_t pointer_button(HTMLSurfaceMouseButton p_button) {
	switch (p_button) {
		case HTML_SURFACE_MOUSE_BUTTON_LEFT: return HCSR_POINTER_BUTTON_PRIMARY;
		case HTML_SURFACE_MOUSE_BUTTON_MIDDLE: return HCSR_POINTER_BUTTON_AUXILIARY;
		case HTML_SURFACE_MOUSE_BUTTON_RIGHT: return HCSR_POINTER_BUTTON_SECONDARY;
		default: return HCSR_POINTER_BUTTON_NONE;
	}
}

static uint32_t map_key(HTMLSurfaceInputKey p_key) {
	switch (p_key) {
		case HTML_SURFACE_INPUT_KEY_BACKSPACE: return HCSR_KEY_BACKSPACE;
		case HTML_SURFACE_INPUT_KEY_TAB: return HCSR_KEY_TAB;
		case HTML_SURFACE_INPUT_KEY_ENTER: return HCSR_KEY_ENTER;
		case HTML_SURFACE_INPUT_KEY_DELETE: return HCSR_KEY_DELETE;
		case HTML_SURFACE_INPUT_KEY_A: return HCSR_KEY_A;
		default: return HCSR_KEY_NONE;
	}
}

static void release_gpu_target(HCSRNewestPresentationOutput *p_state, RenderingServer *p_server, RenderingDevice *p_device) {
	if (p_state->mipmapped_texture.is_valid() && p_server != nullptr) {
		p_server->free_rid(p_state->mipmapped_texture);
		p_state->mipmapped_texture = RID();
	}
	if (p_state->canvas_texture.is_valid() && p_server != nullptr) {
		p_server->free_rid(p_state->canvas_texture);
	}
	if (p_state->rd_texture.is_valid() && p_device != nullptr) {
		p_device->free_rid(p_state->rd_texture);
	}
	p_state->canvas_texture = RID();
	p_state->rd_texture = RID();
}

static bool ensure_gpu_target(HCSRNewestPresentationOutput *p_state, RenderingServer *p_server, RenderingDevice *p_device, const Size2i &p_physical_size) {
    if(!p_device) {
        if(p_state->canvas_texture.is_valid() && p_state->texture->get_width()==p_physical_size.x && p_state->texture->get_height()==p_physical_size.y)return true;
        release_gpu_target(p_state,p_server,nullptr);
        Ref<Image> image=Image::create_empty(p_physical_size.x,p_physical_size.y,p_state->mipmaps,Image::FORMAT_RGBA8);
        p_state->canvas_texture=p_server->texture_2d_create(image);
        if(!p_state->canvas_texture.is_valid())return false;
        p_state->texture->set_external_texture(p_state->canvas_texture,p_physical_size,true);
        return true;
    }
	if (p_state->rd_texture.is_valid()) {
		const RenderingDevice::TextureFormat existing = p_device->texture_get_format(p_state->rd_texture);
		if ((int)existing.width == p_physical_size.x && (int)existing.height == p_physical_size.y) {
			return true;
		}
		release_gpu_target(p_state, p_server, p_device);
	}
	RenderingDevice::TextureFormat format;
	format.format = RenderingDevice::DATA_FORMAT_R8G8B8A8_UNORM;
	format.width = p_physical_size.x;
	format.height = p_physical_size.y;
	format.usage_bits = RenderingDevice::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RenderingDevice::TEXTURE_USAGE_SAMPLING_BIT
			| RenderingDevice::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
	format.shareable_formats.push_back(RenderingDevice::DATA_FORMAT_R8G8B8A8_UNORM);
	format.shareable_formats.push_back(RenderingDevice::DATA_FORMAT_R8G8B8A8_SRGB);
	p_state->rd_texture = p_device->texture_create(format, RenderingDevice::TextureView());
	if (!p_state->rd_texture.is_valid()) {
		return false;
	}
	p_state->canvas_texture = p_server->texture_rd_create(p_state->rd_texture);
	if (!p_state->canvas_texture.is_valid()) {
		release_gpu_target(p_state, p_server, p_device);
		return false;
	}
	p_state->texture->set_external_texture(p_state->canvas_texture, p_physical_size, true);
	return true;
}

static void release_output(HCSRNewestPresentationOutput *output, RenderingServer *server, RenderingDevice *device) {
	release_gpu_target(output, server, device);
	output->texture->release_resources();
	memdelete(output);
}
} // namespace

void HTMLSurfaceHCSRNewestBackend::set_main_presentation_suspended(bool p_suspended) {
	MutexLock lock(state->mutex);
	if (state->main_suspended == p_suspended) return;
	state->main_suspended = p_suspended;
	state->needs_another_frame = true;
	if (p_suspended) RenderingServer::get_singleton()->call_on_render_thread(
			callable_mp_static(&HTMLSurfaceHCSRNewestBackend::_suspend_main_on_render_thread).bind((uint64_t)(uintptr_t)state));
}

void HTMLSurfaceHCSRNewestBackend::_suspend_main_on_render_thread(uint64_t p_state_pointer) {
	State *state = (State *)(uintptr_t)p_state_pointer;
	MutexLock lock(state->mutex);
	if (!state->main_suspended || state->closing) return;
	auto server = RenderingServer::get_singleton();
	auto device = server ? server->get_rendering_device() : nullptr;
	state->scene_renderer.release_output_targets(device, state->rd_texture, state->canvas_texture);
	state->texture->clear_external_texture();
	release_gpu_target(state, server, device);
	state->backdrop.release();
	state->prepared_backdrop.clear();
	state->active_backdrop.clear();
	state->canvas_required = false;
}

void HTMLSurfaceHCSRNewestBackend::_clear_targets_on_render_thread(uint64_t p_state_pointer) {
	State *state = (State *)(uintptr_t)p_state_pointer;
	MutexLock lock(state->mutex);
	auto server = RenderingServer::get_singleton();
	auto device = server ? server->get_rendering_device() : nullptr;
	state->scene_renderer.release_output_targets(device, state->rd_texture, state->canvas_texture);
	state->texture->clear_external_texture();
	release_gpu_target(state, server, device);
	for (const KeyValue<uint64_t, HCSRNewestPresentationOutput *> &entry : state->outputs) {
		state->scene_renderer.release_output_targets(device, entry.value->rd_texture, entry.value->canvas_texture);
		entry.value->texture->clear_external_texture();
		release_gpu_target(entry.value, server, device);
	}
	state->backdrop.release();
}

void HTMLSurfaceHCSRNewestBackend::_prepare_canvas_on_render_thread(uint64_t p_state_pointer, const CanvasRenderTargetPreparation::Input &p_input) {
	State *state = (State *)(uintptr_t)p_state_pointer;
	MutexLock lock(state->mutex);
	if (state->closing || state->terminal || state->main_suspended || !state->canvas_enabled || !state->canvas_required) return;
	auto server = RenderingServer::get_singleton();
	auto device = server != nullptr ? server->get_rendering_device() : nullptr;
	if (state->renderer==HTML_SURFACE_HCSR_NEWEST_OPENGL ? !state->canvas_texture.is_valid() : (!device || !state->rd_texture.is_valid())) return;
	const auto c = state->prepared.background;
	const Color background(c.r*c.a,c.g*c.a,c.b*c.a,c.a);
	const uint64_t start = OS::get_singleton()->get_ticks_usec();
	if (!(state->renderer==HTML_SURFACE_HCSR_NEWEST_OPENGL
        ?state->scene_renderer.draw_gl(state->canvas_texture,state->prepared.physical_size,background,state->mipmaps,&p_input)
        :state->scene_renderer.draw(device, state->rd_texture, background, &p_input))) {
		set_terminal(state,"hcsr_newest could not submit ordered HTML with current canvas input.");
		return;
	}
	state->canvas_recordings++;
	state->canvas_record_ms = double(OS::get_singleton()->get_ticks_usec()-start)/1000.0;
}

void HTMLSurfaceHCSRNewestBackend::_render_on_render_thread(uint64_t p_state_pointer) {
	State *state = (State *)(uintptr_t)p_state_pointer;
	hcsr_draw_packet_t packet_handle = 0;
	HTMLSurfaceHCSRNewestRenderer renderer = HTML_SURFACE_HCSR_NEWEST_CPU;
	Size2i physical_size;
	Color background;
	State::PreparedFrame prepared;
	bool inject_failure = false;
	bool main_suspended = false;
	{
		MutexLock lock(state->mutex);
		if (state->pending_packet == 0) {
			state->render_pending = false;
			return;
		}
		main_suspended = state->main_suspended;
		packet_handle = state->pending_packet;
		renderer = state->renderer;
		prepared = state->prepared;
		physical_size = prepared.physical_size;
		background = Color(prepared.background.r * prepared.background.a, prepared.background.g * prepared.background.a, prepared.background.b * prepared.background.a, prepared.background.a);
		static const bool inject_once = OS::get_singleton()->get_environment("HCSR_RENDER_FAULT_ONCE") == "1";
		inject_failure = inject_once && state->recorded_count > 0 && !state->injected_render_failure;
		if (inject_failure) state->injected_render_failure = true;
	}
	hcsr_draw_packet_view_t packet;
	initialize_abi(packet);
	bool rendered = hcsr_draw_packet_get_view(packet_handle, &packet) == HCSR_OK;
	const uint64_t rendered_generation = rendered ? prepared.generation_base + packet.scene_generation : 0;
	const Size2i rendered_logical_size = rendered
			? Size2i(Math::ceil(packet.viewport_width), Math::ceil(packet.viewport_height))
			: Size2i();
	const uint64_t record_start_usec = OS::get_singleton()->get_ticks_usec();
	hcsr_backdrop_view_t backdrop_view = {};
    backdrop_view.struct_size = sizeof(backdrop_view);
    rendered = rendered && hcsr_draw_packet_get_backdrop_view(packet_handle, &backdrop_view) == HCSR_OK;
    hcsr_hierarchy_view_t hierarchy_view={};hierarchy_view.struct_size=sizeof(hierarchy_view);
    rendered=rendered && hcsr_draw_packet_get_hierarchy_view(packet_handle,&hierarchy_view)==HCSR_OK;
    hcsr_raster_demand_view_t raster_demand={};raster_demand.struct_size=sizeof(raster_demand);
    rendered=rendered && hcsr_draw_packet_get_raster_demand_view(packet_handle,&raster_demand)==HCSR_OK;
    hcsr_resource_liveness_view_t liveness={};liveness.struct_size=sizeof(liveness);
    rendered=rendered && hcsr_draw_packet_get_resource_liveness(packet_handle,&liveness)==HCSR_OK;
    if(rendered && packet.format==HCSR_DRAW_PACKET_FORMAT_SURFACES && hierarchy_view.revision==0)rendered=false;
	float output_scale = rendered ? MAX(float(physical_size.x) / packet.viewport_width, float(physical_size.y) / packet.viewport_height) : 1;
    { MutexLock lock(state->mutex);
        for (const KeyValue<uint64_t, HCSRNewestPresentationOutput *> &entry : state->outputs)
            if (!entry.value->closing && rendered) output_scale = MAX(output_scale, MAX(float(entry.value->physical_size.x) / packet.viewport_width, float(entry.value->physical_size.y) / packet.viewport_height));
    }
    const uint64_t atlas_start_usec = OS::get_singleton()->get_ticks_usec();
    const bool valid_packet = rendered;
    const bool textured = rendered && !inject_failure && state->scene_renderer.prepare(packet, liveness, state->document, output_scale, backdrop_view,hierarchy_view,raster_demand,renderer!=HTML_SURFACE_HCSR_NEWEST_CPU,renderer==HTML_SURFACE_HCSR_NEWEST_OPENGL);
	const bool canvas_required = !main_suspended && textured && renderer != HTML_SURFACE_HCSR_NEWEST_CPU && prepared.canvas_enabled && state->scene_renderer.has_document_backdrops();
    const uint64_t atlas_end_usec = OS::get_singleton()->get_ticks_usec();
	if (textured) {
		RenderingServer *server = RenderingServer::get_singleton();
		RenderingDevice *device = server ? server->get_rendering_device() : nullptr;
		auto draw_output = [&](HCSRNewestPresentationOutput *output, const Size2i &size, const Color &clear) {
			if (renderer == HTML_SURFACE_HCSR_NEWEST_CPU) {
				Ref<Image> image = Image::create_empty(size.x, size.y, false, Image::FORMAT_RGBA8);
				state->scene_renderer.draw_cpu(image, clear);
				if (output->mipmaps) image->generate_mipmaps();
				output->texture->update_from_image(image);
				return true;
			}
            if(renderer==HTML_SURFACE_HCSR_NEWEST_OPENGL) {
                if(output->canvas_texture.is_valid() && (output->texture->get_width()!=size.x || output->texture->get_height()!=size.y))state->scene_renderer.release_gl_output(output->canvas_texture);
                return ensure_gpu_target(output,server,nullptr,size) && state->scene_renderer.draw_gl(output->canvas_texture,size,clear,output->mipmaps);
            }
			if (!device || !ensure_gpu_target(output, server, device, size)
					|| !state->scene_renderer.draw(device, output->rd_texture, clear)) return false;
			if (output->mipmaps) {
				if (!output->mipmapped_texture.is_valid()) output->mipmapped_texture = server->texture_drawable_create(size.x, size.y,
						RenderingServerEnums::TEXTURE_DRAWABLE_FORMAT_RGBA8_SRGB, Color(0, 0, 0, 0), true);
				server->texture_drawable_copy_level_zero(output->canvas_texture, output->mipmapped_texture);
				// Average premultiplied sRGB directly; alpha-weighting again would
				// convert the mip into straight color and brighten translucent edges.
				server->texture_drawable_generate_mipmaps(output->mipmapped_texture, false);
				output->texture->set_external_texture(output->mipmapped_texture, size, true);
			}
			return true;
		};
		// Main presentation is recorded at the canvas boundary when it needs
		// current host pixels. Independent outputs keep their explicit clear.
		if (main_suspended) rendered = !device || state->scene_renderer.prepare_gpu_resources(device);
		else if (canvas_required) rendered = renderer==HTML_SURFACE_HCSR_NEWEST_OPENGL ? ensure_gpu_target(state,server,nullptr,physical_size)
            :device && ensure_gpu_target(state,server,device,physical_size) && state->scene_renderer.prepare_gpu_resources(device);
		else rendered = draw_output(state, physical_size, background);
		MutexLock lock(state->mutex);
		Vector<uint64_t> retired;
		for (const KeyValue<uint64_t, HCSRNewestPresentationOutput *> &entry : state->outputs) {
			HCSRNewestPresentationOutput *output = entry.value;
			if (output->closing) { retired.push_back(entry.key); continue; }
			if (rendered) rendered = draw_output(output, output->physical_size, Color(0, 0, 0, 0));
			if (rendered) output->active_generation = rendered_generation;
		}
		for (uint64_t id : retired) {state->scene_renderer.release_gl_output(state->outputs[id]->canvas_texture); release_output(state->outputs[id], server, device); state->outputs.erase(id); }
	} else {
		rendered = false;
	}
    // Ordinary drawing uploads the shared atlas before the mask borrows it.
    if(rendered && !main_suspended) {
		state->prepared_backdrop=state->backdrop.update(packet_handle,rendered_logical_size,physical_size,state->scene_renderer);
		// The packet counts from the current document; the view counts across documents.
		HTMLGPUBackdropFrame &backdrop_frame = state->prepared_backdrop;
		if (backdrop_frame.frame_generation != 0) {
			backdrop_frame.frame_generation = backdrop_frame.main_target_generation = backdrop_frame.backdrop_mask_generation = rendered_generation;
			for (auto &effect : backdrop_frame.effects) {
				effect.generation = rendered_generation;
			}
		}
	}
    static const bool record_profile = OS::get_singleton()->get_environment("HCSR_RECORD_PROFILE") == "1";
    if (record_profile) {
        const uint64_t now = OS::get_singleton()->get_ticks_usec();
        print_line("HCSR_RECORD_DETAIL|" + uitos(atlas_start_usec - record_start_usec) + "|" + uitos(atlas_end_usec - atlas_start_usec) + "|" + uitos(now - atlas_end_usec) + "|" + uitos(packet.index_count));
    }
    bool atlas_dump_pending = false;
    if (valid_packet && HCSRNewestRasterResources::atlas_dump_enabled()) {
        MutexLock lock(state->mutex);
        atlas_dump_pending = state->raster_resources.dump_atlas_if_changed(state->document,
                uint64_t(uintptr_t(state)), state->scene, packet);
    }
	hcsr_draw_packet_destroy(packet_handle);
	const double record_seconds = (double)(OS::get_singleton()->get_ticks_usec() - record_start_usec) / 1000000.0;
	double input_to_visible_seconds = 0.0;
	{
		MutexLock lock(state->mutex);
		if (state->pending_packet == packet_handle) {
			state->pending_packet = 0;
		}
		state->render_pending = false;
		state->canvas_required = rendered && canvas_required;
        state->needs_another_frame |= state->raster_resources.has_pending_glyphs();
        state->needs_another_frame |= atlas_dump_pending;
		if (rendered && !state->closing) {
			state->last_render_failure = String();
			state->presentation_changed = true;
			state->metadata.generation = rendered_generation;
			state->metadata.host_frame_number = prepared.host_frame;
			state->metadata.timeline_time_seconds = prepared.time_seconds;
			state->recorded_count++;
			if (renderer != HTML_SURFACE_HCSR_NEWEST_CPU) state->gpu_recorded_count++;
			state->metadata.logical_size = rendered_logical_size;
			state->metadata.physical_size = physical_size;
			state->active_generation = rendered_generation;
			state->active_backdrop = state->prepared_backdrop;
			if (state->input_queued_usec != 0) {
				input_to_visible_seconds = (double)(OS::get_singleton()->get_ticks_usec() - state->input_queued_usec) / 1000000.0;
				state->input_queued_usec = 0;
			}
		} else if (!state->closing) {
			if (valid_packet) {
				// GPU allocation/recording failures do not invalidate the scene or
				// the last published texture. Retry at the next synchronous frame.
				const String reason = inject_failure ? "Injected rendering failure." : textured
					? "HTML GPU recording failed; retrying." : "HTML rendering preparation failed; retrying.";
				if (state->last_render_failure.is_empty()) ERR_PRINT(reason);
				state->last_render_failure = reason;
				state->recoverable_render_failures++;
				state->needs_another_frame = true;
			} else set_terminal(state, "hcsr_newest returned an invalid scene publication.");
		}
	}
	HCSRNewestPerformanceMonitor::update_presentation((uint64_t)state, record_seconds, input_to_visible_seconds);
}

Error HTMLSurfaceHCSRNewestBackend::_rebuild_scene() {
	ERR_FAIL_NULL_V(state, ERR_UNAVAILABLE);
	if (document.is_null() || !document->is_source_valid()) return ERR_INVALID_DATA;
	String html = document->get_html();
	if (html.is_empty() && !document->get_html_file().is_empty()) {
		HTMLAssetResource asset;
		String error;
		if (HTMLGodotAssetProvider::load_asset(document, document->get_html_file(), asset, &error) != OK) {
			set_terminal(state, error, true);
			return ERR_CANT_OPEN;
		}
		html = String::utf8((const char *)asset.bytes.ptr(), asset.bytes.size());
	}
	if (html.strip_edges().is_empty()) {
		const String source = document->get_html_file().is_empty() ? "inline HTML" : document->get_html_file();
		set_terminal(state, vformat("HTML document is empty (%s). Provide HTML content or a non-empty HTML file.", source), true);
		return ERR_INVALID_DATA;
	}
	if (state->text_enabled) state->text.configure(document, html + document->get_css());
	String resource_base_path = document->get_html_file().is_empty()
            ? document->get_resource_root() : document->get_html_file().get_base_dir();
    if (resource_base_path.is_empty()) resource_base_path = "res://";
    Vector<CharString> stylesheet_bytes, stylesheet_base_bytes;
	HashSet<String> linked_stylesheet_paths;
	String stylesheet_error;
	if (append_document_stylesheets(document, html, stylesheet_bytes, stylesheet_base_bytes, resource_base_path, linked_stylesheet_paths, stylesheet_error, state->text_enabled ? &state->text : nullptr) != OK) {
		set_terminal(state, stylesheet_error.is_empty() ? "hcsr_newest could not resolve a linked stylesheet." : stylesheet_error, true);
		return ERR_CANT_OPEN;
	}
	for (const String &path : document->get_css_files()) {
		if (path.is_empty()) {
			continue;
		}
		String resolved_path;
		String error;
		if (HTMLGodotAssetProvider::resolve_asset_path(document, path, resolved_path, &error) != OK) {
			set_terminal(state, error, true);
			return ERR_CANT_OPEN;
		}
		// Resolve before loading so cross-source duplicates incur neither I/O nor
		// text decoding. Linked sheets and css_files are discovery paths for the
		// same document resource, not separate cascade origins. Deliberate repeats
		// within either source remain ordered as authored.
		if (linked_stylesheet_paths.has(resolved_path)) {
			continue;
		}
		HTMLAssetResource asset;
		if (HTMLGodotAssetProvider::load_asset(document, path, asset, &error) != OK) {
			set_terminal(state, error, true);
			return ERR_CANT_OPEN;
		}
		stylesheet_bytes.push_back(String::utf8((const char *)asset.bytes.ptr(), asset.bytes.size()).utf8());
        stylesheet_base_bytes.push_back(asset.path.get_base_dir().utf8());
        if (state->text_enabled) state->text.add_stylesheet(String::utf8((const char *)asset.bytes.ptr(), asset.bytes.size()), asset.path.get_base_dir());
	}
	if (!document->get_css().is_empty()) {
        stylesheet_bytes.push_back(document->get_css().utf8());
        stylesheet_base_bytes.push_back(resource_base_path.utf8());
    }
	Vector<hcsr_utf8_t> stylesheets, stylesheet_bases;
	stylesheets.resize(stylesheet_bytes.size());
    stylesheet_bases.resize(stylesheet_base_bytes.size());
	for (int index = 0; index < stylesheet_bytes.size(); index++) {
        stylesheets.write[index] = utf8_view(stylesheet_bytes[index]);
        stylesheet_bases.write[index] = utf8_view(stylesheet_base_bytes[index]);
    }
	CharString html_bytes = html.utf8();
	CharString resource_base = resource_base_path.utf8();
	hcsr_source_desc_t source_desc;
	initialize_abi(source_desc);
	source_desc.html = utf8_view(html_bytes);
	source_desc.style_sheets = stylesheets.ptr();
	source_desc.style_sheet_count = stylesheets.size();
	source_desc.resource_base = utf8_view(resource_base);
    source_desc.style_sheet_bases = stylesheet_bases.ptr();
	if (state->scene != 0) hcsr_scene_destroy(state->scene);
	if (state->source != 0) hcsr_source_destroy(state->source);
	state->scene = 0;
	state->source = 0;
    if (state->text_enabled) {
        if (hcsr_runtime_set_text_shaper(state->runtime, HCSRNewestText::callback, &state->text) != HCSR_OK
            || hcsr_runtime_set_ligature_caret_provider(state->runtime,HCSRNewestText::caret_callback,&state->text) != HCSR_OK
            || hcsr_runtime_set_glyph_outline_provider(state->runtime, HCSRNewestText::outline_callback, &state->text) != HCSR_OK) {
            set_terminal(state, "hcsr_newest could not install the host font service.");
            return ERR_CANT_CREATE;
        }
    }
    if (hcsr_runtime_set_image_resolver(state->runtime,
            [](void *user, const hcsr_utf8_t *source, float *width, float *height) -> int32_t {
                State *owner = static_cast<State *>(user);
                const Size2i size = owner->raster_resources.resolve_size(owner->document,
                        String::utf8(source->data, source->length));
                *width = size.x; *height = size.y;
                return size.x > 0 && size.y > 0;
            }, state) != HCSR_OK) {
        set_terminal(state, "hcsr_newest could not install the host image service.");
        return ERR_CANT_CREATE;
    }
    if (hcsr_runtime_set_image_orientation(state->runtime,
            [](void *user,const hcsr_utf8_t *source)->int32_t {
                State *owner=static_cast<State *>(user);
                return owner->raster_resources.resolve_orientation(owner->document,String::utf8(source->data,source->length));
            },state)!=HCSR_OK) {
        set_terminal(state,"hcsr_newest could not install encoded image orientation metadata.");
        return ERR_CANT_CREATE;
    }
    if (hcsr_runtime_set_image_pixels(state->runtime,
            [](void *user, const hcsr_utf8_t *source, int32_t width, int32_t height, hcsr_image_pixels_t *output) -> int32_t {
                State *owner = static_cast<State *>(user);
                return owner->raster_resources.copy_source_pixels(owner->document,
                        String::utf8(source->data, source->length), width, height, owner->borrowed_image_pixels, *output);
            }, state) != HCSR_OK) {
        set_terminal(state, "hcsr_newest could not install the host image pixel service.");
        return ERR_CANT_CREATE;
    }
    if (hcsr_runtime_set_image_tile_pixels(state->runtime,
            [](void *user,const hcsr_utf8_t *source,int32_t width,int32_t height,float content_width,float content_height,hcsr_image_pixels_t *output) -> int32_t {
                State *owner=static_cast<State *>(user);
                return owner->raster_resources.copy_tile_pixels(owner->document,String::utf8(source->data,source->length),
                        width,height,content_width,content_height,owner->borrowed_image_pixels,*output);
            },state)!=HCSR_OK) {
        set_terminal(state,"hcsr_newest could not install the SVG tile pixel service.");
        return ERR_CANT_CREATE;
    }
    if(hcsr_runtime_set_image_mask_pixels(state->runtime,
            [](void *user,const hcsr_utf8_t *source,int32_t width,int32_t height,float reference_width,float reference_height,uint32_t mode,hcsr_image_pixels_t *output)->int32_t {
                State *owner=static_cast<State *>(user);
                return owner->raster_resources.copy_mask_pixels(owner->document,String::utf8(source->data,source->length),
                    width,height,reference_width,reference_height,mode,owner->borrowed_image_pixels,*output);
            },state)!=HCSR_OK) {
        set_terminal(state,"hcsr_newest could not install the SVG mask pixel service.");return ERR_CANT_CREATE;
    }
    if (hcsr_runtime_set_stylesheet_resolver(state->runtime, resolve_stylesheet, state) != HCSR_OK) {
        set_terminal(state, "hcsr_newest could not install the host stylesheet service.");
        return ERR_CANT_CREATE;
    }
	static const bool profile = OS::get_singleton()->get_environment("HCSR_RECORD_PROFILE") == "1";
	const uint64_t source_start = profile ? OS::get_singleton()->get_ticks_usec() : 0;
	if (hcsr_source_create(state->runtime, &source_desc, &state->source) != HCSR_OK) {
		set_terminal(state, scene_error(state, "hcsr_newest could not create the document source."));
		return ERR_INVALID_DATA;
	}
	hcsr_scene_desc_t scene_desc;
	initialize_abi(scene_desc);
	scene_desc.viewport_width = state->logical_size.x;
	scene_desc.viewport_height = state->logical_size.y;
	scene_desc.device_scale = state->device_scale;
	const uint64_t scene_start = profile ? OS::get_singleton()->get_ticks_usec() : 0;
	if (hcsr_scene_create(state->source, &scene_desc, &state->scene) != HCSR_OK) {
		set_terminal(state, scene_error(state, "hcsr_newest could not create the scene."));
		return ERR_CANT_CREATE;
	}
	state->generation_base = state->queued_generation;
	if (profile) {
		const uint64_t scene_end = OS::get_singleton()->get_ticks_usec();
		print_line("HCSR_SCENE_CREATE|" + uitos(scene_start - source_start) + "|" + uitos(scene_end - scene_start));
	}
	// Submit accepted startup updates before the first step can build a packet.
	for (const State::PendingMutationBatch &batch : state->pending_mutations) {
		Vector<hcsr_mutation_t> mutations;
		for (const State::PendingMutation &owned : batch.mutations) {
			hcsr_mutation_t mutation = owned.mutation;
			mutation.element_id = utf8_view(owned.id);
			mutation.name = utf8_view(owned.name);
			mutation.value = utf8_view(owned.value);
			mutations.push_back(mutation);
		}
		// Preloading is optional: unloading a hint must not lose accepted markup.
		const uint64_t preload = state->preloads.has(batch.preload) ? batch.preload : 0;
		const hcsr_result_t mutation_result = hcsr_scene_apply_mutations_with_preload(state->scene, mutations.ptr(), mutations.size(), preload);
		if (mutation_result == HCSR_INVALID_ARGUMENT || mutation_result == HCSR_UNSUPPORTED || mutation_result == HCSR_NOT_FOUND) {
			state->last_mutation_rejection = scene_error(state, "Queued startup HTML mutation was rejected.");
			state->mutation_rejected_frames++;
			ERR_PRINT(state->last_mutation_rejection);
			continue;
		}
		if (mutation_result != HCSR_OK) {
			set_terminal(state, scene_error(state, "hcsr_newest could not apply queued startup mutations."));
			state->pending_mutations.clear();
			return ERR_INVALID_DATA;
		}
	}
	state->pending_mutations.clear();
	state->document_dirty = false;
	state->metadata.logical_size = state->logical_size;
	state->metadata.physical_size = state->physical_size;
	state->metadata.device_scale_factor = state->device_scale;
	return OK;
}

void HTMLSurfaceHCSRNewestBackend::mark_document_dirty() {
	MutexLock lock(state->mutex);
	if (state->terminal_recoverable_on_document_change) {
		state->terminal = false;
		state->terminal_recoverable_on_document_change = false;
		state->terminal_reason = String();
	}
	state->pending_mutations.clear();
	state->document_dirty = true;
	state->needs_another_frame = true;
}

void HTMLSurfaceHCSRNewestBackend::set_size(const Size2i &p_size) {
	set_viewport_configuration(p_size, state->device_scale, Size2i());
}

void HTMLSurfaceHCSRNewestBackend::set_device_scale_factor(float p_device_scale_factor) {
	set_viewport_configuration(state->logical_size, p_device_scale_factor, Size2i());
}

void HTMLSurfaceHCSRNewestBackend::set_physical_size(const Size2i &p_physical_size) {
	set_viewport_configuration(state->logical_size, state->device_scale, p_physical_size);
}

void HTMLSurfaceHCSRNewestBackend::set_viewport_configuration(const Size2i &p_size, float p_device_scale_factor, const Size2i &p_physical_size) {
	MutexLock lock(state->mutex);
	const Size2i logical_size = Size2i(MAX(1, p_size.x), MAX(1, p_size.y));
	const float device_scale = MAX(0.01f, p_device_scale_factor);
	const Size2i physical_size = p_physical_size.x > 0 && p_physical_size.y > 0
			? p_physical_size
			: Size2i(MAX(1, Math::ceil(logical_size.x * device_scale)), MAX(1, Math::ceil(logical_size.y * device_scale)));
	if (state->logical_size != logical_size || state->physical_size != physical_size || !Math::is_equal_approx(state->device_scale, device_scale)) {
		state->logical_size = logical_size;
		state->physical_size = physical_size;
		state->device_scale = device_scale;
		state->needs_another_frame = true;
	}
}

void HTMLSurfaceHCSRNewestBackend::set_document(const Ref<HTMLDocument> &p_document) {
	document = p_document;
	MutexLock lock(state->mutex);
	if (state->document == p_document) return;
	state->pending_mutations.clear();
	state->document = p_document;
	state->document_dirty = true;
	state->needs_another_frame = true;
}

void HTMLSurfaceHCSRNewestBackend::set_transparent_background(bool p_transparent_background) {
	MutexLock lock(state->mutex);
	if (state->background.a != (p_transparent_background ? 0.0f : 1.0f)) state->needs_another_frame = true;
	state->background.a = p_transparent_background ? 0.0f : 1.0f;
}

void HTMLSurfaceHCSRNewestBackend::set_background_color(const Color &p_background_color) {
	MutexLock lock(state->mutex);
	if (state->background != p_background_color) state->needs_another_frame = true;
	state->background = p_background_color;
}

void HTMLSurfaceHCSRNewestBackend::set_placeholder_background(const Color &p_color) {
	MutexLock lock(state->mutex);
	state->placeholder = p_color;
}

Error HTMLSurfaceHCSRNewestBackend::update_compositor(double p_timeline_time_seconds, bool *r_needs_output, bool *r_needs_begin_frame) {
	MutexLock lock(state->mutex);
	if (r_needs_output != nullptr) *r_needs_output = false;
	if (r_needs_begin_frame != nullptr) *r_needs_begin_frame = state->needs_another_frame;
	// Requests may arrive during script execution. Only the host's frame
	// boundary may flush mutations and build the packet for rendering.
	return state->terminal && !state->terminal_recoverable_on_document_change ? ERR_CANT_CREATE : OK;
}

Error HTMLSurfaceHCSRNewestBackend::prepare_host_frame(uint64_t p_host_frame, double p_timeline_time_seconds) {
	MutexLock lock(state->mutex);
	// A terminal failure has already been reported. Wait for an authored
	// document change to recover eligible source-loading failures instead of
	// emitting the same preparation error at every frame boundary.
	if (state->terminal) return OK;
	if (state->closing) return OK;
	if (state->render_pending) {
		state->synchronization_failures++;
		set_terminal(state, "Previous HTML frame was not recorded before the next host frame boundary.");
		return ERR_BUSY;
	}
    const uint64_t environment_msec=OS::get_singleton()->get_ticks_msec();
    if(environment_msec>=state->color_environment_poll_msec) {
        state->color_environment_poll_msec=environment_msec+1000;
        DisplayServer *display=DisplayServer::get_singleton();
        hcsr_environment_t environment={};
        environment.struct_size=sizeof(environment);
        environment.device_scale=state->device_scale;
        environment.initial_font_size=16;
        environment.color_bits=8;
        environment.horizontal_segments=environment.vertical_segments=1;
        environment.display_mode=2; // Native application, not a browser tab.
        environment.pointer_accuracy=2;environment.hover_capability=1;environment.any_pointer=6;
        environment.preferred_scheme=display && display->is_dark_mode_supported() && display->is_dark_mode()?1:0;
        if(display) {
            float screen_scale=MAX(.01f,display->screen_get_scale());
            Size2i screen_size=display->screen_get_size();
            environment.device_width=screen_size.x/screen_scale;
            environment.device_height=screen_size.y/screen_scale;
            auto mode=display->window_get_mode();
            if(mode==DisplayServerEnums::WINDOW_MODE_FULLSCREEN || mode==DisplayServerEnums::WINDOW_MODE_EXCLUSIVE_FULLSCREEN)environment.display_mode=3;
        }
        if(OS::get_singleton()->get_environment("HCSR_FORCED_COLORS")=="1")environment.flags|=HCSR_ENV_FORCED_COLORS;
        const String platform=OS::get_singleton()->get_name();
        if(platform=="Android" || platform=="iOS") {
            environment.pointer_accuracy=1;environment.hover_capability=0;environment.any_pointer=1;
        }
#ifdef WINDOWS_ENABLED
        HIGHCONTRASTW contrast={};contrast.cbSize=sizeof(contrast);
        if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0) && (contrast.dwFlags&HCF_HIGHCONTRASTON)) {
            environment.flags|=HCSR_ENV_FORCED_COLORS;const COLORREF canvas=GetSysColor(COLOR_WINDOW);
            environment.preferred_scheme=(GetRValue(canvas)+GetGValue(canvas)+GetBValue(canvas))<384?1:0;
        }
        BOOL animations=TRUE;
        if(SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animations,0) && !animations)environment.flags|=HCSR_ENV_REDUCED_MOTION;
        if(GetSystemMetrics(SM_DIGITIZER)&(NID_INTEGRATED_TOUCH|NID_EXTERNAL_TOUCH))environment.any_pointer|=1;
#endif
        environment.contrast_preference=(environment.flags&HCSR_ENV_FORCED_COLORS)?1:0;
        if(memcmp(&environment,&state->environment_inputs,sizeof(environment))!=0) {
            if(hcsr_runtime_set_environment(state->runtime,&environment,nullptr,0)!=HCSR_OK)return ERR_CANT_CREATE;
            state->environment_inputs=environment;state->needs_another_frame=true;
        }
    }
	if (!state->document_dirty && !state->needs_another_frame && state->preparation_count != 0) return OK;
	const uint64_t preparation_start_usec = OS::get_singleton()->get_ticks_usec();
	if (state->document_dirty) {
		const Error rebuild = _rebuild_scene();
		if (rebuild != OK) {
			return state->terminal_recoverable_on_document_change ? OK : rebuild;
		}
	}
	if (state->scene == 0) return ERR_UNCONFIGURED;
	hcsr_step_desc_t step;
	initialize_abi(step);
	step.flags = HCSR_STEP_BUILD_PACKET;
	// Keep the screen-space packet as an explicit diagnostic/CPU reference.
    const bool gpu_geometry = state->renderer != HTML_SURFACE_HCSR_NEWEST_CPU
        && OS::get_singleton()->get_environment("HCSR_CPU_GEOMETRY") != "1";
    step.packet_format = gpu_geometry ? HCSR_DRAW_PACKET_FORMAT_SURFACES : HCSR_DRAW_PACKET_FORMAT_1;
    if(gpu_geometry)step.flags|=HCSR_STEP_LOCAL_HIERARCHY;
	step.paint_mode = state->text_enabled ? HCSR_PAINT_MODE_DIRECT : HCSR_PAINT_MODE_DIRECT_IMAGES;
	step.time_seconds = p_timeline_time_seconds;
	step.viewport_width = state->logical_size.x;
	step.viewport_height = state->logical_size.y;
	step.device_scale = state->device_scale;
    // Gather physical output demand before source painting. Device scale remains
    // a layout/metadata input; explicit output sizes can be independent of it.
    float raster_density = MAX(float(state->physical_size.x) / state->logical_size.x,
            float(state->physical_size.y) / state->logical_size.y);
    for (const KeyValue<uint64_t, HCSRNewestPresentationOutput *> &entry : state->outputs)
        if (!entry.value->closing) raster_density = MAX(raster_density,
                MAX(float(entry.value->physical_size.x) / state->logical_size.x,
                        float(entry.value->physical_size.y) / state->logical_size.y));
    step.raster_density = CLAMP(raster_density, 0.01f, 16.0f);
	hcsr_step_result_t result;
	initialize_abi(result);
	if (hcsr_scene_step(state->scene, &step, &result, &state->pending_packet) != HCSR_OK || state->pending_packet == 0) {
		set_terminal(state, scene_error(state, "hcsr_newest could not advance the scene."));
		return ERR_INVALID_DATA;
	}
	if (result.flags & HCSR_STEP_RESULT_MUTATION_REJECTED) {
		state->last_mutation_rejection = scene_error(state, "Deferred HTML mutation target was rejected.");
		state->mutation_rejected_frames++;
		ERR_PRINT(state->last_mutation_rejection);
	}
	hcsr_scene_profile_t profile;
	initialize_abi(profile);
	if (hcsr_scene_get_profile(state->scene, &profile) == HCSR_OK) {
		state->profile = profile;
		HCSRNewestPerformanceMonitor::update_scene((uint64_t)state, profile);
	}
	state->needs_another_frame = (result.flags & HCSR_STEP_RESULT_NEEDS_ANOTHER_STEP) != 0;
	state->prepared.host_frame = p_host_frame;
	state->prepared.time_seconds = p_timeline_time_seconds;
	state->prepared.physical_size = state->physical_size;
	state->prepared.background = state->background;
	state->prepared.canvas_enabled = state->canvas_enabled;
	state->preparation_count++;
	state->preparation_milliseconds = (double)(OS::get_singleton()->get_ticks_usec() - preparation_start_usec) / 1000.0;
	state->maximum_preparation_milliseconds = MAX(state->maximum_preparation_milliseconds, state->preparation_milliseconds);
	// Announce the generation of the drawing itself, which rendering reports once
	// active. result.scene_generation counts steps, including those that change nothing.
	hcsr_draw_packet_view_t prepared_view;
	initialize_abi(prepared_view);
	if (hcsr_draw_packet_get_view(state->pending_packet, &prepared_view) == HCSR_OK) state->queued_generation = state->generation_base + prepared_view.scene_generation;
	state->prepared.generation_base = state->generation_base;
	state->render_pending = true;
	// The canvas item needs to know in this frame whether the drawing reads what is
	// behind it, before the canvas is drawn. Recording confirms it afterwards.
	hcsr_backdrop_view_t backdrop_view = {};
	backdrop_view.struct_size = sizeof(backdrop_view);
	if (state->canvas_enabled && state->renderer != HTML_SURFACE_HCSR_NEWEST_CPU && !state->main_suspended &&
			hcsr_draw_packet_get_backdrop_view(state->pending_packet, &backdrop_view) == HCSR_OK) {
		for (size_t index = 0; index < backdrop_view.effect_count; index++) {
			state->canvas_required |= (backdrop_view.effects[index].flags & 1) != 0;
		}
	}
	RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&HTMLSurfaceHCSRNewestBackend::_render_on_render_thread).bind((uint64_t)(uintptr_t)state));
	return OK;
}

void HTMLSurfaceHCSRNewestBackend::prepare_without_document() {
	bool cleared = false;
	{
		MutexLock lock(state->mutex);
		if (state->closing || state->render_pending) return;
		// Nothing can be prepared until a document arrives, which asks for a frame itself.
		state->needs_another_frame = false;
		if (state->document.is_valid() || (state->scene == 0 && state->active_generation == 0)) return;
		if (state->scene != 0) hcsr_scene_destroy(state->scene);
		if (state->source != 0) hcsr_source_destroy(state->source);
		state->scene = 0;
		state->source = 0;
		state->canvas_required = false;
		state->prepared_backdrop.clear();
		state->active_backdrop.clear();
		state->active_generation = 0;
		for (const KeyValue<uint64_t, HCSRNewestPresentationOutput *> &entry : state->outputs) entry.value->active_generation = 0;
		cleared = true;
		RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&HTMLSurfaceHCSRNewestBackend::_clear_targets_on_render_thread).bind((uint64_t)(uintptr_t)state));
	}
	if (cleared) {
		RenderingServer::get_singleton()->sync();
		MutexLock lock(state->mutex);
		if (!state->main_suspended) state->texture->update_placeholder(state->physical_size, Color(0, 0, 0, 0));
		for (const KeyValue<uint64_t, HCSRNewestPresentationOutput *> &entry : state->outputs) {
			if (!entry.value->closing) entry.value->texture->update_placeholder(entry.value->physical_size, Color(0, 0, 0, 0));
		}
		state->presentation_changed = true;
	}
}

Ref<CanvasRenderTargetPreparation> HTMLSurfaceHCSRNewestBackend::get_canvas_render_target_preparation() const {
	MutexLock lock(state->mutex);
	if (state->canvas_input_probe.is_valid()) return state->canvas_input_probe;
	if (state->canvas_enabled && state->canvas_required) return state->canvas_preparation;
	return Ref<CanvasRenderTargetPreparation>();
}

bool HTMLSurfaceHCSRNewestBackend::uses_ordered_backdrop_submission() const {
	return state->renderer != HTML_SURFACE_HCSR_NEWEST_CPU;
}

void HTMLSurfaceHCSRNewestBackend::set_backdrop_filter_enabled(bool p_enabled) {
	MutexLock lock(state->mutex);
	if (state->canvas_enabled == p_enabled) return;
	state->canvas_enabled = p_enabled;
	state->needs_another_frame = true;
}

Dictionary HTMLSurfaceHCSRNewestBackend::trim_process_managed_memory() {
    MutexLock lock(state->mutex);
    Dictionary result;
    hcsr_memory_trim_result_t stats;
    initialize_abi(stats);
    if (state->closing || hcsr_process_trim_managed_memory(state->runtime, &stats) != HCSR_OK) return result;
    result["elapsed_ms"] = stats.elapsed_milliseconds;
    result["managed_before"] = stats.managed_before;
    result["managed_after"] = stats.managed_after;
    result["committed_before"] = stats.committed_before;
    result["committed_after"] = stats.committed_after;
    return result;
}

void HTMLSurfaceHCSRNewestBackend::_collect_atlas_statistics_on_render_thread(uint64_t p_state_pointer) {
	State *state = (State *)(uintptr_t)p_state_pointer;
	MutexLock lock(state->mutex);
	if (state->closing) return;
	state->image_atlas_statistics = state->scene_renderer.get_statistics();
	state->image_atlas_statistics.merge(state->backdrop.get_statistics());
}

Dictionary HTMLSurfaceHCSRNewestBackend::get_frame_synchronization() const {
	// The shared atlas is owned by the render thread across all views.
	// Synchronize only for this explicit diagnostics query, before locking the view.
	RenderingServer *server = RenderingServer::get_singleton();
	if (server) {
		server->call_on_render_thread(callable_mp_static(&HTMLSurfaceHCSRNewestBackend::_collect_atlas_statistics_on_render_thread).bind((uint64_t)(uintptr_t)state));
		if (!server->is_on_render_thread()) server->sync();
	}
	MutexLock lock(state->mutex);
	Dictionary result;
	result["canvas_recordings"] = int64_t(state->canvas_recordings);
	result["canvas_record_ms"] = state->canvas_record_ms;
	result["canvas_input_required"] = state->canvas_required;
	if (state->canvas_input_probe.is_valid()) result["canvas_input_probe"] = state->canvas_input_probe->get_diagnostics();
	const char *renderer_names[] = { "cpu", "d3d12", "vulkan", "metal", "opengl3" };
	result["renderer"] = renderer_names[state->renderer];
	result["prepared_host_frame"] = state->prepared.host_frame;
	result["prepared_time_seconds"] = state->prepared.time_seconds;
	result["recorded_host_frame"] = state->metadata.host_frame_number;
	result["prepared_generation"] = state->queued_generation;
	result["recorded_generation"] = state->active_generation;
	result["preparations"] = state->preparation_count;
	result["recordings"] = state->recorded_count;
	result["gpu_recordings"] = state->gpu_recorded_count;
	result["render_path"] = state->renderer == HTML_SURFACE_HCSR_NEWEST_CPU ? "cpu_reference" : state->renderer==HTML_SURFACE_HCSR_NEWEST_OPENGL ? "opengl_surface_instances" : "rendering_device";
	result["failures"] = state->synchronization_failures;
	result["recoverable_render_failures"] = state->recoverable_render_failures;
	result["last_render_failure"] = state->last_render_failure;
	result["pending"] = state->render_pending;
	result["pending_startup_mutation_batches"] = state->pending_mutations.size();
	result["terminal"] = state->terminal;
	result["terminal_reason"] = state->terminal_reason;
	result["last_mutation_rejection"] = state->last_mutation_rejection;
	result["mutation_rejected_frames"] = state->mutation_rejected_frames;
	result["image_atlas"] = state->image_atlas_statistics;
	result["main_presentation_suspended"] = state->main_suspended;
	result["fonts"] = state->text.get_statistics();
	Dictionary memory;
	hcsr_scene_memory_stats_t stats; initialize_abi(stats);
	if (state->scene && hcsr_scene_get_memory_stats(state->scene, &stats) == HCSR_OK) {
		memory["process_managed_heap_bytes"] = stats.process_managed_heap_bytes;
		memory["process_gc_committed_bytes"] = stats.process_gc_committed_bytes;
		memory["process_gc_last_heap_bytes"] = stats.process_gc_heap_bytes;
		memory["process_gc_last_fragmented_bytes"] = stats.process_gc_fragmented_bytes;
		memory["process_server_gc"] = bool(stats.flags & 1);
		memory["process_runtime_count"] = stats.process_runtime_count;
		memory["process_scene_count"] = stats.process_scene_count;
		memory["scene_objects"] = stats.scene_objects;
		memory["scene_computed_properties"] = stats.scene_computed_properties;
		memory["scene_cascaded_properties"] = stats.scene_cascaded_properties;
		memory["scene_raster_bytes"] = stats.scene_raster_bytes;
		memory["scene_raster_entries"] = stats.scene_raster_entries;
		memory["cached_native_packet_payload_bytes"] = stats.cached_native_packet_bytes;
		memory["cached_managed_draw_count"] = stats.cached_managed_draw_count;
		memory["cached_managed_surface_count"] = stats.cached_managed_surface_count;
	}
	// Deliberately opt-in: this walks live document data, never on the render hot path.
	static const bool memory_census_enabled = OS::get_singleton()->get_environment("HCSR_MEMORY_CENSUS") == "1";
	if (memory_census_enabled && state->scene != 0) {
		static const char *names[] = {"unknown", "node_slots", "child_slots", "components", "computed_maps", "cascaded_maps", "style_prototypes", "style_values", "node_style_text_strings", "text_runs", "glyphs", "text_placements", "text_segments", "text_breaks", "bidi_levels", "layout_fragments", "surface_pages", "draw_pages", "raster_active", "raster_inactive", "scratch_vertices", "scratch_draws", "scratch_surfaces", "compiler_rule_lists", "compiled_specified_declarations", "compiled_expanded_declarations", "compiled_selector_lists", "inline_style_inputs", "cascade_combination_inputs", "element_attributes", "unresolved_cascade_maps"};
		uint32_t count = 0;
		if (hcsr_scene_get_memory_census(state->scene, nullptr, 0, &count) == HCSR_BUFFER_TOO_SMALL && count <= 1024) {
			Vector<hcsr_memory_census_entry_t> entries;
			entries.resize(count);
			if (hcsr_scene_get_memory_census(state->scene, entries.ptrw(), count, &count) == HCSR_OK) {
				Dictionary census;
				for (uint32_t i = 0; i < count; i++) {
					const auto &entry = entries[i];
					Dictionary counter;
					counter["containers"] = entry.containers;
					counter["items"] = entry.items;
					counter["capacity"] = entry.capacity;
					counter["known_payload_bytes"] = entry.known_payload_bytes;
					counter["payload_measured"] = bool(entry.flags & 1);
					census[entry.category < sizeof(names) / sizeof(names[0]) ? String(names[entry.category]) : itos(entry.category)] = counter;
				}
				memory["census"] = census;
			}
		}
	}
	memory["fonts"] = result["fonts"];
	memory["atlas_cpu_pixel_bytes"] = state->image_atlas_statistics.get("atlas_cpu_pixel_bytes", 0);
    for(const char *key:{"atlas_pool_id","atlas_pool_views","shared_atlas_cpu_pixel_bytes","shared_atlas_gpu_bytes","shared_atlas_entries","shared_atlas_glyphs"})memory[key]=state->image_atlas_statistics.get(key,0);
	memory["main_presentation_suspended"] = state->main_suspended;
	result["memory"] = memory;
	result["preparation_ms"] = state->preparation_milliseconds;
	result["maximum_preparation_ms"] = state->maximum_preparation_milliseconds;
	Dictionary stages;
	stages["rule_compilation_ms"] = state->profile.rule_compilation_seconds * 1000.0;
	stages["cascade_ms"] = state->profile.cascade_seconds * 1000.0;
	stages["computed_tree_ms"] = state->profile.computed_tree_seconds * 1000.0;
	stages["generated_content_ms"] = state->profile.generated_content_seconds * 1000.0;
	stages["animation_configuration_ms"] = state->profile.animation_configuration_seconds * 1000.0;
	stages["full_cascade_count"] = state->profile.full_cascade_count;
	stages["structural_cascade_count"] = state->profile.structural_cascade_count;
	stages["layout_pass_count"] = state->profile.layout_pass_count;
	result["scene_stages"] = stages;
	hcsr_preload_usage_t usage; initialize_abi(usage);
	Dictionary preload_usage;
	if (state->scene != 0 && hcsr_scene_get_preload_usage(state->scene, &usage) == HCSR_OK) {
		preload_usage["exact_source"] = usage.exact_source != 0;
		preload_usage["token_count"] = usage.token_count;
		preload_usage["reused_token_count"] = usage.reused_token_count;
	}
	result["preload_usage"] = preload_usage;
	return result;
}

void HTMLSurfaceHCSRNewestBackend::render_placeholder(const String &p_marker) {
	bool can_render = false;
	bool show_placeholder = false;
	Size2i placeholder_size;
	Color placeholder_color;
	{
		MutexLock lock(state->mutex);
		can_render = !state->closing && !state->terminal && state->document.is_valid() && state->document->is_source_valid();
		show_placeholder = !state->main_suspended && state->active_generation == 0 && !state->render_pending;
		placeholder_size = state->physical_size;
		placeholder_color = state->placeholder;
	}
	if (show_placeholder) {
		texture->update_placeholder(placeholder_size, placeholder_color, p_marker);
	}
	if (can_render) {
		bool needs_output = false;
		bool needs_begin_frame = false;
		const double timeline_time_seconds = OS::get_singleton() != nullptr
				? (double)OS::get_singleton()->get_ticks_usec() / 1000000.0
				: 0.0;
		update_compositor(timeline_time_seconds, &needs_output, &needs_begin_frame);
	}
}

bool HTMLSurfaceHCSRNewestBackend::poll_pending_output(bool *r_waiting_for_completion) {
	MutexLock lock(state->mutex);
	if (r_waiting_for_completion != nullptr) *r_waiting_for_completion = state->render_pending;
	const bool changed = state->presentation_changed;
	state->presentation_changed = false;
	return changed;
}

bool HTMLSurfaceHCSRNewestBackend::has_pending_output() const { MutexLock lock(state->mutex); return state->render_pending || state->presentation_changed; }
bool HTMLSurfaceHCSRNewestBackend::has_pending_frame_request() const { MutexLock lock(state->mutex); return state->needs_another_frame; }
uint64_t HTMLSurfaceHCSRNewestBackend::get_last_queued_frame_generation() const { MutexLock lock(state->mutex); return state->queued_generation; }
uint64_t HTMLSurfaceHCSRNewestBackend::get_active_frame_generation() const { MutexLock lock(state->mutex); return state->active_generation; }
bool HTMLSurfaceHCSRNewestBackend::has_terminal_render_failure() const { MutexLock lock(state->mutex); return state->terminal; }
String HTMLSurfaceHCSRNewestBackend::get_terminal_render_failure_reason() const { MutexLock lock(state->mutex); return state->terminal_reason; }
Error HTMLSurfaceHCSRNewestBackend::submit_cpu_frame(const HTMLCPUFrame &p_frame) { (void)p_frame; return ERR_UNAVAILABLE; }

Error HTMLSurfaceHCSRNewestBackend::_queue_input(const hcsr_input_event_t &p_event, const CharString &p_payload) {
	MutexLock lock(state->mutex);
	if (state->scene == 0) return ERR_UNCONFIGURED;
	const Error result = hcsr_scene_enqueue_input(state->scene, &p_event, 1, p_payload.get_data(), p_payload.length()) == HCSR_OK ? OK : ERR_INVALID_DATA;
	if (result == OK) {
		state->needs_another_frame = true;
		if (state->input_queued_usec == 0) state->input_queued_usec = OS::get_singleton()->get_ticks_usec();
	}
	return result;
}

Error HTMLSurfaceHCSRNewestBackend::mouse_move(const Point2 &p_position, int p_modifiers, bool &r_visual_state_changed) {
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_POINTER_MOVE; event.x = p_position.x; event.y = p_position.y; event.code = 1; event.modifiers = input_modifiers(p_modifiers);
	event.pointer_type = HCSR_POINTER_MOUSE; event.button = HCSR_POINTER_BUTTON_NONE; event.buttons = pointer_buttons(p_modifiers);
	r_visual_state_changed = true;
	return _queue_input(event);
}

Error HTMLSurfaceHCSRNewestBackend::mouse_down(const Point2 &p_position, HTMLSurfaceMouseButton p_button, int p_modifiers, int p_click_count) {
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_POINTER_BUTTON; event.flags = HCSR_INPUT_PRESSED; event.x = p_position.x; event.y = p_position.y; event.code = 1; event.modifiers = input_modifiers(p_modifiers);
	event.pointer_type = HCSR_POINTER_MOUSE; event.button = pointer_button(p_button); event.buttons = pointer_buttons(p_modifiers); event.click_count = MAX(1, p_click_count);
	return _queue_input(event);
}

Error HTMLSurfaceHCSRNewestBackend::mouse_up(const Point2 &p_position, HTMLSurfaceMouseButton p_button, int p_modifiers, int p_click_count) {
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_POINTER_BUTTON; event.flags = HCSR_INPUT_RELEASED; event.x = p_position.x; event.y = p_position.y; event.code = 1; event.modifiers = input_modifiers(p_modifiers);
	event.pointer_type = HCSR_POINTER_MOUSE; event.button = pointer_button(p_button); event.buttons = pointer_buttons(p_modifiers); event.click_count = MAX(1, p_click_count);
	return _queue_input(event);
}

Error HTMLSurfaceHCSRNewestBackend::pointer_cancel(const Point2 &p_position, int p_pointer_id) {
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_POINTER_BUTTON; event.flags = HCSR_INPUT_CANCELED; event.x = p_position.x; event.y = p_position.y; event.code = p_pointer_id;
	event.pointer_type = HCSR_POINTER_MOUSE; event.button = HCSR_POINTER_BUTTON_PRIMARY;
	return _queue_input(event);
}

Error HTMLSurfaceHCSRNewestBackend::notify_pointer_leave(const Point2 &p_position, bool p_cancel_pressed_interaction, int p_pointer_id) {
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_POINTER_LEAVE;
	event.x = p_position.x;
	event.y = p_position.y;
	event.code = p_pointer_id;
	event.pointer_type = HCSR_POINTER_MOUSE;
	event.button = HCSR_POINTER_BUTTON_NONE;
	const Error leave_result = _queue_input(event);
	if (leave_result != OK || !p_cancel_pressed_interaction) return leave_result;
	return pointer_cancel(p_position, p_pointer_id);
}

Error HTMLSurfaceHCSRNewestBackend::scroll_element_into_view(const StringName &p_id, const StringName &p_block_alignment) {
    MutexLock lock(state->mutex);
    if (state->closing || state->scene == 0) return ERR_UNCONFIGURED;
    const CharString id = String(p_id).utf8();
    const CharString alignment = String(p_block_alignment).utf8();
    if (hcsr_scene_scroll_element_into_view(state->scene, utf8_view(id), utf8_view(alignment)) != HCSR_OK)
        return ERR_INVALID_PARAMETER;
    state->needs_another_frame = true;
    return OK;
}

Error HTMLSurfaceHCSRNewestBackend::begin_scrollbar_interaction(const Point2 &p_position, double p_event_time_seconds, bool &r_consumed) {
	MutexLock lock(state->mutex);
	if (state->scene == 0) { r_consumed = false; return ERR_UNCONFIGURED; }
	uint8_t consumed = 0;
	if (hcsr_scene_begin_scrollbar_interaction(state->scene, p_position.x, p_position.y,
			p_event_time_seconds, &consumed) != HCSR_OK) {
		r_consumed = false;
		return ERR_INVALID_DATA;
	}
	r_consumed = consumed != 0;
	if (r_consumed) state->needs_another_frame = true;
	return OK;
}

Error HTMLSurfaceHCSRNewestBackend::update_scrollbar_interaction(const Point2 &p_position, bool &r_consumed) {
	MutexLock lock(state->mutex);
	if (state->scene == 0) { r_consumed = false; return ERR_UNCONFIGURED; }
	uint8_t consumed = 0;
	if (hcsr_scene_update_scrollbar_interaction(state->scene, p_position.x, p_position.y, &consumed) != HCSR_OK) {
		r_consumed = false;
		return ERR_INVALID_DATA;
	}
	r_consumed = consumed != 0;
	if (r_consumed) state->needs_another_frame = true;
	return OK;
}

Error HTMLSurfaceHCSRNewestBackend::end_scrollbar_interaction(bool &r_consumed) {
	MutexLock lock(state->mutex);
	if (state->scene == 0) { r_consumed = false; return ERR_UNCONFIGURED; }
	uint8_t consumed = 0;
	if (hcsr_scene_end_scrollbar_interaction(state->scene, &consumed) != HCSR_OK) {
		r_consumed = false;
		return ERR_INVALID_DATA;
	}
	r_consumed = consumed != 0;
	if (r_consumed) state->needs_another_frame = true;
	return OK;
}

Error HTMLSurfaceHCSRNewestBackend::wheel(const Point2 &p_position, const Vector2 &p_delta) {
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_WHEEL; event.x = p_position.x; event.y = p_position.y; event.delta_x = p_delta.x; event.delta_y = p_delta.y;
	return _queue_input(event);
}

Error HTMLSurfaceHCSRNewestBackend::key_down(HTMLSurfaceInputKey p_key, int p_modifiers) {
	const uint32_t key = map_key(p_key);
	if (key == HCSR_KEY_NONE) return ERR_UNAVAILABLE;
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_KEY; event.code = key; event.flags = HCSR_INPUT_PRESSED; event.modifiers = input_modifiers(p_modifiers);
	return _queue_input(event);
}

Error HTMLSurfaceHCSRNewestBackend::key_up(HTMLSurfaceInputKey p_key, int p_modifiers) {
	const uint32_t key = map_key(p_key);
	if (key == HCSR_KEY_NONE) return ERR_UNAVAILABLE;
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_KEY; event.code = key; event.flags = HCSR_INPUT_RELEASED; event.modifiers = input_modifiers(p_modifiers);
	return _queue_input(event);
}

Error HTMLSurfaceHCSRNewestBackend::text_input(const String &p_text) {
	const CharString payload = p_text.utf8();
	hcsr_input_event_t event;
	initialize_abi(event);
	event.kind = HCSR_INPUT_TEXT; event.payload_length = payload.length();
	return _queue_input(event, payload);
}

Error HTMLSurfaceHCSRNewestBackend::copy_selection(String &r_text) {
	MutexLock lock(state->mutex);
	if (state->scene == 0 || state->document_dirty) return ERR_UNCONFIGURED;
	size_t required = 0;
	const hcsr_result_t result = hcsr_scene_copy_selection(state->scene, nullptr, 0, &required);
	if (result != HCSR_BUFFER_TOO_SMALL || required == 0) return ERR_UNAVAILABLE;
	Vector<char> value;
	value.resize(required);
	if (hcsr_scene_copy_selection(state->scene, value.ptrw(), value.size(), &required) != HCSR_OK) return ERR_UNAVAILABLE;
	r_text = String::utf8(value.ptr());
	return OK;
}

Error HTMLSurfaceHCSRNewestBackend::paste_text(const String &p_text) {
	const CharString payload = p_text.utf8();
	hcsr_input_event_t event; initialize_abi(event);
	event.kind = HCSR_INPUT_PASTE;
	event.payload_length = payload.length();
	return _queue_input(event, payload);
}

Error HTMLSurfaceHCSRNewestBackend::_apply_mutation(const hcsr_mutation_t &p_mutation, uint64_t p_preload) {
	return _apply_mutations(&p_mutation, 1, p_preload);
}

Error HTMLSurfaceHCSRNewestBackend::_apply_mutations(const hcsr_mutation_t *p_mutations, int p_count, uint64_t p_preload) {
	MutexLock lock(state->mutex);
	if (state->closing || state->document.is_null()) return ERR_UNCONFIGURED;
	if (state->terminal) return ERR_CANT_CREATE;
	if (state->scene == 0 || state->document_dirty) {
		State::PendingMutationBatch batch;
		batch.preload = p_preload;
		for (int index = 0; index < p_count; index++) {
			const hcsr_mutation_t &mutation = p_mutations[index];
			State::PendingMutation owned;
			owned.mutation = mutation;
			owned.id = String::utf8(mutation.element_id.data, mutation.element_id.length).utf8();
			owned.name = mutation.name.length ? String::utf8(mutation.name.data, mutation.name.length).utf8() : CharString();
			owned.value = mutation.value.length ? String::utf8(mutation.value.data, mutation.value.length).utf8() : CharString();
			if ((owned.id.is_empty() && mutation.kind != HCSR_MUTATION_SET_BODY_INNER_HTML && mutation.kind != HCSR_MUTATION_FOCUS) || ((mutation.kind == HCSR_MUTATION_SET_ATTRIBUTE || mutation.kind == HCSR_MUTATION_REMOVE_ATTRIBUTE) && owned.name.is_empty())) return ERR_INVALID_PARAMETER;
			// Startup batches precede scene creation. Reject unreadable fragments now,
			// just as the scene ABI does, instead of terminalizing on first draw.
			if ((mutation.kind == HCSR_MUTATION_SET_INNER_HTML || mutation.kind == HCSR_MUTATION_INSERT_HTML ||
						mutation.kind == HCSR_MUTATION_SET_BODY_INNER_HTML) &&
					hcsr_validate_html_fragment(state->runtime, utf8_view(owned.value)) != HCSR_OK) {
				return ERR_INVALID_DATA;
			}
			// No borrowed ABI pointers survive this call; views are rebuilt at replay.
			owned.mutation.element_id = {};
			owned.mutation.name = {};
			owned.mutation.value = {};
			batch.mutations.push_back(owned);
		}
		state->pending_mutations.push_back(batch);
	} else {
		const hcsr_result_t mutation_result = hcsr_scene_apply_mutations_with_preload(state->scene, p_mutations, p_count, p_preload);
		if (mutation_result == HCSR_NOT_FOUND) return ERR_DOES_NOT_EXIST;
		if (mutation_result != HCSR_OK) return ERR_INVALID_DATA;
	}
	state->needs_another_frame = true;
	if (state->input_queued_usec == 0) state->input_queued_usec = OS::get_singleton()->get_ticks_usec();
	return OK;
}

Error HTMLSurfaceHCSRNewestBackend::set_element_text(const StringName &p_id, const String &p_text) {
	const CharString id = String(p_id).utf8(); const CharString value = p_text.utf8();
	hcsr_mutation_t mutation; initialize_abi(mutation); mutation.kind = HCSR_MUTATION_SET_TEXT; mutation.element_id = utf8_view(id); mutation.value = utf8_view(value);
	return _apply_mutation(mutation);
}

uint64_t HTMLSurfaceHCSRNewestBackend::preload_page(const String &p_html) {
	MutexLock lock(state->mutex);
	if (state->closing || state->runtime == 0) return 0;
	const CharString source = p_html.utf8();
	hcsr_preload_t id = 0;
	if (hcsr_page_preload(state->runtime, utf8_view(source), &id) != HCSR_OK) return 0;
	state->preloads.insert(id);
	return id;
}
Error HTMLSurfaceHCSRNewestBackend::unload_page(uint64_t p_preload) {
	MutexLock lock(state->mutex);
	if (!state->preloads.has(p_preload)) return ERR_INVALID_PARAMETER;
	const hcsr_result_t result = hcsr_page_unload(p_preload);
	state->preloads.erase(p_preload);
	return result == HCSR_OK ? OK : ERR_INVALID_PARAMETER;
}
Error HTMLSurfaceHCSRNewestBackend::set_element_inner_html_with_preload(const StringName &p_id, const String &p_html_fragment, uint64_t p_preload) {
	const CharString id = String(p_id).utf8();
	const CharString value = p_html_fragment.utf8();
	hcsr_mutation_t mutation; initialize_abi(mutation);
	mutation.kind = HCSR_MUTATION_SET_INNER_HTML;
	mutation.element_id = utf8_view(id); mutation.value = utf8_view(value);
	return _apply_mutation(mutation, p_preload);
}

Error HTMLSurfaceHCSRNewestBackend::set_element_inner_html(const StringName &p_id, const String &p_html_fragment) {
	const CharString id = String(p_id).utf8();
	const CharString value = p_html_fragment.utf8();
	hcsr_mutation_t mutation;
	initialize_abi(mutation);
	mutation.kind = HCSR_MUTATION_SET_INNER_HTML;
	mutation.element_id = utf8_view(id);
	mutation.value = utf8_view(value);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::set_body_inner_html(const String &p_html_fragment) {
	const CharString value = p_html_fragment.utf8();
	hcsr_mutation_t mutation;
	initialize_abi(mutation);
	mutation.kind = HCSR_MUTATION_SET_BODY_INNER_HTML;
	mutation.value = utf8_view(value);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::set_element_attribute(const StringName &p_id, const StringName &p_name, const String &p_value) {
	const CharString id = String(p_id).utf8(); const CharString name = String(p_name).utf8(); const CharString value = p_value.utf8();
	hcsr_mutation_t mutation; initialize_abi(mutation); mutation.kind = HCSR_MUTATION_SET_ATTRIBUTE; mutation.element_id = utf8_view(id); mutation.name = utf8_view(name); mutation.value = utf8_view(value);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::remove_element_attribute(const StringName &p_id, const StringName &p_name) {
	const CharString id = String(p_id).utf8(); const CharString name = String(p_name).utf8();
	hcsr_mutation_t mutation; initialize_abi(mutation); mutation.kind = HCSR_MUTATION_REMOVE_ATTRIBUTE; mutation.element_id = utf8_view(id); mutation.name = utf8_view(name);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::set_element_style(const StringName &p_id, const String &p_css_text) {
	const CharString id = String(p_id).utf8(); const CharString value = p_css_text.utf8();
	hcsr_mutation_t mutation; initialize_abi(mutation); mutation.kind = HCSR_MUTATION_SET_STYLE; mutation.element_id = utf8_view(id); mutation.value = utf8_view(value);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::replace_stylesheet_text(const StringName &p_style_id, const String &p_css_text) {
	const CharString id = String(p_style_id).utf8();
	const CharString value = p_css_text.utf8();
	hcsr_mutation_t mutation;
	initialize_abi(mutation);
	mutation.kind = HCSR_MUTATION_REPLACE_STYLESHEET;
	mutation.element_id = utf8_view(id);
	mutation.value = utf8_view(value);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::set_form_control_value(const StringName &p_id, const String &p_value) {
	const CharString id = String(p_id).utf8(); const CharString value = p_value.utf8();
	hcsr_mutation_t mutation; initialize_abi(mutation); mutation.kind = HCSR_MUTATION_SET_FORM_VALUE; mutation.element_id = utf8_view(id); mutation.value = utf8_view(value);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::set_form_control_checked(const StringName &p_id, bool p_checked) {
	const CharString id = String(p_id).utf8();
	hcsr_mutation_t mutation; initialize_abi(mutation); mutation.kind = HCSR_MUTATION_SET_CHECKED; mutation.element_id = utf8_view(id); mutation.integer_value = p_checked ? 1 : 0;
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::focus_element(const StringName &p_id) {
	if (String(p_id).is_empty()) return ERR_INVALID_PARAMETER;
	const CharString id = String(p_id).utf8();
	hcsr_mutation_t mutation;
	initialize_abi(mutation);
	mutation.kind = HCSR_MUTATION_FOCUS;
	mutation.element_id = utf8_view(id);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::blur_focused_element() {
	hcsr_mutation_t mutation;
	initialize_abi(mutation);
	mutation.kind = HCSR_MUTATION_FOCUS;
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::set_text_selection(const StringName &p_id, int p_start, int p_end) {
	HTMLFormControlState current;
	if (!get_form_control_state(p_id, current)) return ERR_DOES_NOT_EXIST;
	auto utf16_offset = [&](int offset) {
		int result = 0;
		for (int i = 0; i < CLAMP(offset, 0, current.value.length()); i++) result += current.value[i] > 0xffff ? 2 : 1;
		return result;
	};
	const CharString id = String(p_id).utf8();
	const CharString end = itos(utf16_offset(p_end)).utf8();
	hcsr_mutation_t mutation; initialize_abi(mutation);
	mutation.kind = HCSR_MUTATION_SET_TEXT_SELECTION;
	mutation.element_id = utf8_view(id);
	mutation.integer_value = utf16_offset(p_start);
	mutation.value = utf8_view(end);
	return _apply_mutation(mutation);
}

Error HTMLSurfaceHCSRNewestBackend::apply_element_mutations(const Array &p_mutations) {
	if (p_mutations.is_empty()) return OK;
	Vector<CharString> ids;
	Vector<CharString> names;
	Vector<CharString> values;
	Vector<hcsr_mutation_t> mutations;
	ids.resize(p_mutations.size());
	names.resize(p_mutations.size());
	values.resize(p_mutations.size());
	mutations.resize(p_mutations.size());
	for (int index = 0; index < p_mutations.size(); index++) {
		const Variant &entry = p_mutations[index];
		if (entry.get_type() != Variant::DICTIONARY) return ERR_INVALID_PARAMETER;
		const Dictionary value = entry;
		const String operation = value.get("operation", String());
		ids.write[index] = String(value.get("id", StringName())).utf8();
		names.write[index] = String(value.get("name", StringName())).utf8();
		values.write[index] = String(value.get("value", String())).utf8();
		hcsr_mutation_t &mutation = mutations.write[index];
		initialize_abi(mutation);
		mutation.element_id = utf8_view(ids[index]);
		mutation.name = utf8_view(names[index]);
		mutation.value = utf8_view(values[index]);
		if (operation == "set_text") mutation.kind = HCSR_MUTATION_SET_TEXT;
		else if (operation == "set_attribute") mutation.kind = HCSR_MUTATION_SET_ATTRIBUTE;
		else if (operation == "remove_attribute") mutation.kind = HCSR_MUTATION_REMOVE_ATTRIBUTE;
		else if (operation == "set_style") mutation.kind = HCSR_MUTATION_SET_STYLE;
		else if (operation == "set_value") mutation.kind = HCSR_MUTATION_SET_FORM_VALUE;
		else if (operation == "set_checked") {
			mutation.kind = HCSR_MUTATION_SET_CHECKED;
			mutation.integer_value = value.get("value", false) ? 1 : 0;
		} else if (operation == "set_inner_html") mutation.kind = HCSR_MUTATION_SET_INNER_HTML;
		else if (operation == "insert_html") {
			// Inserts before the element child at "index"; a missing or negative index appends.
			mutation.kind = HCSR_MUTATION_INSERT_HTML;
			mutation.integer_value = int(value.get("index", -1));
		} else if (operation == "remove_element") mutation.kind = HCSR_MUTATION_REMOVE_ELEMENT;
		else if (operation == "move_element") {
			mutation.kind = HCSR_MUTATION_MOVE_ELEMENT;
			mutation.integer_value = int(value.get("index", -1));
		}
		else return ERR_UNAVAILABLE;
	}
	return _apply_mutations(mutations.ptr(), mutations.size());
}

bool HTMLSurfaceHCSRNewestBackend::hit_test(const Point2 &p_position, HTMLElementHit &r_hit) const {
	MutexLock lock(state->mutex);
	if (state->scene == 0) return false;
	hcsr_hit_t hit; initialize_abi(hit);
	if (hcsr_scene_hit_test(state->scene, p_position.x, p_position.y, &hit) != HCSR_OK || hit.object_id == 0) return false;
	Vector<char> id; id.resize(MAX((size_t)1, hit.element_id_bytes)); size_t required = 0;
	if (hcsr_scene_copy_element_id(state->scene, hit.object_id, id.ptrw(), id.size(), &required) != HCSR_OK) return false;
	r_hit = HTMLElementHit();
	r_hit.stable_target_id = hit.object_id;
	r_hit.element_id = StringName(String::utf8(id.ptr()));
	size_t tag_required = 0;
	if (hcsr_scene_copy_element_tag_name(state->scene, hit.object_id, nullptr, 0, &tag_required) != HCSR_BUFFER_TOO_SMALL || tag_required == 0) return false;
	Vector<char> tag;
	tag.resize(tag_required);
	if (hcsr_scene_copy_element_tag_name(state->scene, hit.object_id, tag.ptrw(), tag.size(), &tag_required) != HCSR_OK) return false;
	r_hit.tag_name = StringName(String::utf8(tag.ptr()));
	r_hit.bounds = Rect2(hit.bounds.x, hit.bounds.y, hit.bounds.width, hit.bounds.height);
	r_hit.disabled = (hit.flags & HCSR_HIT_DISABLED) != 0;
	r_hit.editable = (hit.flags & HCSR_HIT_EDITABLE) != 0;
	r_hit.checked = (hit.flags & HCSR_HIT_CHECKED) != 0;
	r_hit.focused = (hit.flags & HCSR_HIT_FOCUSED) != 0;
	const bool select_option_hit = (hit.flags & HCSR_HIT_SELECT_OPTION) != 0;
	r_hit.suppresses_host_activation = r_hit.tag_name == SNAME("select") && !select_option_hit;
	const CharString action_name = String("data-godot-action").utf8();
	size_t action_required = 0;
	const hcsr_result_t action_query = hcsr_scene_copy_element_attribute(state->scene, hit.object_id,
			utf8_view(action_name), nullptr, 0, &action_required);
	// A click on the collapsed select only opens its scene-owned popup. Expose
	// the authored form action when a popup option is committed, not when the
	// user merely opens the control.
	if (action_query == HCSR_BUFFER_TOO_SMALL && action_required > 0
			&& (r_hit.tag_name != SNAME("select") || select_option_hit)) {
		Vector<char> action;
		action.resize(action_required);
		if (hcsr_scene_copy_element_attribute(state->scene, hit.object_id, utf8_view(action_name),
				action.ptrw(), action.size(), &action_required) == HCSR_OK) {
			HTMLElementAttribute attribute;
			attribute.name = SNAME("data-godot-action");
			attribute.value = String::utf8(action.ptr());
			r_hit.attributes.push_back(attribute);
		}
	}
	return true;
}

bool HTMLSurfaceHCSRNewestBackend::get_element_rect(const StringName &p_id, Rect2 &r_rect) const {
	MutexLock lock(state->mutex);
	if (state->scene == 0 || state->document_dirty || p_id == StringName()) return false;
	const CharString id = String(p_id).utf8();
	hcsr_hit_t hit;
	initialize_abi(hit);
	if (hcsr_scene_get_element_rect(state->scene, utf8_view(id), &hit) != HCSR_OK || hit.object_id == 0) return false;
	r_rect = Rect2(hit.bounds.x, hit.bounds.y, hit.bounds.width, hit.bounds.height);
	return true;
}

bool HTMLSurfaceHCSRNewestBackend::get_form_control_state(const StringName &p_id, HTMLFormControlState &r_state) {
	MutexLock lock(state->mutex);
	// The old scene is not authoritative while replacement and startup writes
	// wait in the wrapper. In particular, do not elide an A -> B -> A write
	// against the old scene's A value.
	if (state->scene == 0 || state->document_dirty) return false;
	const CharString id = String(p_id).utf8();
	hcsr_form_control_state_t source;
	initialize_abi(source);
	if (hcsr_scene_get_form_control_state(state->scene, utf8_view(id), &source) != HCSR_OK || source.object_id == 0) return false;
	Vector<char> value;
	value.resize(MAX((size_t)1, source.value_bytes));
	size_t required = 0;
	if (hcsr_scene_copy_form_control_value(state->scene, source.object_id, value.ptrw(), value.size(), &required) != HCSR_OK) return false;
	size_t tag_required = 0;
	if (hcsr_scene_copy_element_tag_name(state->scene, source.object_id, nullptr, 0, &tag_required) != HCSR_BUFFER_TOO_SMALL || tag_required == 0) return false;
	Vector<char> tag;
	tag.resize(tag_required);
	if (hcsr_scene_copy_element_tag_name(state->scene, source.object_id, tag.ptrw(), tag.size(), &tag_required) != HCSR_OK) return false;
	r_state = HTMLFormControlState();
	r_state.element_id = p_id;
	r_state.tag_name = StringName(String::utf8(tag.ptr()));
	r_state.value = String::utf8(value.ptr());
	r_state.checked = (source.flags & HCSR_FORM_CONTROL_CHECKED) != 0;
	r_state.selected = (source.flags & HCSR_FORM_CONTROL_SELECTED) != 0;
	r_state.selected_index = source.selected_index;
	r_state.focused = (source.flags & HCSR_FORM_CONTROL_FOCUSED) != 0;
	r_state.selection_offsets_present = (source.flags & HCSR_FORM_CONTROL_SELECTION_OFFSETS) != 0;
	if (r_state.selection_offsets_present) {
		auto scalar_offset = [&](uint64_t offset) {
			int index = 0;
			uint64_t units = 0;
			while (index < r_state.value.length() && units < offset) units += r_state.value[index++] > 0xffff ? 2 : 1;
			return index;
		};
		r_state.selection_start = scalar_offset(source.reserved[0]);
		r_state.selection_end = scalar_offset(source.reserved[1]);
	}
	return true;
}

void HTMLSurfaceHCSRNewestBackend::get_frame_metadata(HTMLFrameMetadata &r_metadata) const { MutexLock lock(state->mutex); r_metadata = state->metadata; }
Ref<Texture2D> HTMLSurfaceHCSRNewestBackend::get_texture() const { return texture; }
Ref<HTMLTexture2D> HTMLSurfaceHCSRNewestBackend::get_html_texture() const { return texture; }

uint64_t HTMLSurfaceHCSRNewestBackend::create_presentation_output(const Size2i &p_size, bool p_mipmaps) {
	if (p_size.x <= 0 || p_size.y <= 0) return 0;
	MutexLock lock(state->mutex);
	HCSRNewestPresentationOutput *output = memnew(HCSRNewestPresentationOutput);
	output->physical_size = p_size;
	output->mipmaps = p_mipmaps;
	output->texture.instantiate();
	const uint64_t id = state->next_output_id++;
	state->outputs.insert(id, output);
	state->needs_another_frame = true;
	return id;
}

Error HTMLSurfaceHCSRNewestBackend::resize_presentation_output(uint64_t p_id, const Size2i &p_size) {
	if (p_size.x <= 0 || p_size.y <= 0) return ERR_INVALID_PARAMETER;
	MutexLock lock(state->mutex);
	HCSRNewestPresentationOutput **output = state->outputs.getptr(p_id);
	if (output == nullptr || (*output)->closing) return ERR_DOES_NOT_EXIST;
	if ((*output)->physical_size != p_size) {
		(*output)->physical_size = p_size;
		state->needs_another_frame = true;
	}
	return OK;
}

void HTMLSurfaceHCSRNewestBackend::destroy_presentation_output(uint64_t p_id) {
	MutexLock lock(state->mutex);
	HCSRNewestPresentationOutput **output = state->outputs.getptr(p_id);
	if (output == nullptr) return;
	// Retire on the render thread after previously queued drawing.
	(*output)->closing = true;
	state->needs_another_frame = true;
}

Ref<Texture2D> HTMLSurfaceHCSRNewestBackend::get_presentation_output_texture(uint64_t p_id) const {
	MutexLock lock(state->mutex);
	HCSRNewestPresentationOutput *const *output = state->outputs.getptr(p_id);
	return output != nullptr && !(*output)->closing ? Ref<Texture2D>((*output)->texture) : Ref<Texture2D>();
}

uint64_t HTMLSurfaceHCSRNewestBackend::get_presentation_output_generation(uint64_t p_id) const {
	MutexLock lock(state->mutex);
	HCSRNewestPresentationOutput *const *output = state->outputs.getptr(p_id);
	return output != nullptr && !(*output)->closing ? (*output)->active_generation : 0;
}

HTMLSurfaceHCSRNewestBackend::HTMLSurfaceHCSRNewestBackend(HTMLSurfaceHCSRNewestRenderer p_renderer) {
	texture.instantiate();
	state = memnew(State);
	if (p_renderer != HTML_SURFACE_HCSR_NEWEST_CPU) state->canvas_preparation = Ref<HCSRCanvasPreparation>(memnew(HCSRCanvasPreparation(state)));
	if (p_renderer != HTML_SURFACE_HCSR_NEWEST_CPU && OS::get_singleton()->get_environment("HCSR_CANVAS_INPUT_TEST") == "1") {
		state->canvas_input_probe = Ref<HCSRCanvasInputProbe>(memnew(HCSRCanvasInputProbe));
	}
	state->renderer = p_renderer;
	state->texture = texture;
	if (hcsr_scene_abi_version() != HCSR_SCENE_ABI_VERSION_26 || hcsr_runtime_create(&state->runtime) != HCSR_OK) {
		set_terminal(state, "hcsr_newest scene ABI initialization failed.");
	}
}

void HTMLSurfaceHCSRNewestBackend::_destroy_state_on_render_thread(uint64_t p_state_pointer) {
	State *state = (State *)(uintptr_t)p_state_pointer;
	if (state->canvas_preparation.is_valid()) state->canvas_preparation->disconnect();
	if (state->canvas_input_probe.is_valid()) state->canvas_input_probe->disconnect();
	RenderingServer *server = RenderingServer::get_singleton();
	RenderingDevice *device = server != nullptr ? server->get_rendering_device() : nullptr;
	{
		MutexLock lock(state->mutex);
		if (state->pending_packet != 0) hcsr_draw_packet_destroy(state->pending_packet);
		for (const KeyValue<uint64_t, HCSRNewestPresentationOutput *> &entry : state->outputs) release_output(entry.value, server, device);
		state->outputs.clear();
        state->backdrop.release();
		state->scene_renderer.release(device);
		release_gpu_target(state, server, device);
		if (state->scene != 0) hcsr_scene_destroy(state->scene);
		if (state->source != 0) hcsr_source_destroy(state->source);
		for (uint64_t id : state->preloads) hcsr_page_unload(id);
		if (state->runtime != 0) hcsr_runtime_destroy(state->runtime);
		state->texture.unref();
	}
	memdelete(state);
}

HTMLSurfaceHCSRNewestBackend::~HTMLSurfaceHCSRNewestBackend() {
	if (state == nullptr) return;
	HCSRNewestPerformanceMonitor::remove((uint64_t)state);
	{
		MutexLock lock(state->mutex);
		state->closing = true;
	}
	RenderingServer *server = RenderingServer::get_singleton();
	if (server != nullptr) {
		server->call_on_render_thread(callable_mp_static(&HTMLSurfaceHCSRNewestBackend::_destroy_state_on_render_thread).bind((uint64_t)(uintptr_t)state));
		if (!server->is_on_render_thread()) server->sync();
	} else {
		_destroy_state_on_render_thread((uint64_t)(uintptr_t)state);
	}
	state = nullptr;
	document.unref();
	texture.unref();
}

void HTMLSurfaceHCSRNewestBackend::get_gpu_backdrop_frame(HTMLGPUBackdropFrame &r_frame) const { MutexLock lock(state->mutex); r_frame = state->active_backdrop; }

Error HTMLSurfaceHCSRNewestBackend::capture_process_memory(const String &p_directory, int p_timeout_seconds) {
    if(p_timeout_seconds<1 || p_timeout_seconds>120 || p_directory.is_empty())return ERR_INVALID_PARAMETER;
    // Quiesce pending packet/resource work before the process-wide diagnostic.
    // The main thread remains blocked, so no other view advances its scene.
    auto *server=RenderingServer::get_singleton();if(server)server->sync();
    MutexLock lock(state->mutex);
    if(state->closing)return ERR_UNCONFIGURED;
    const auto directory=ProjectSettings::get_singleton()->globalize_path(p_directory).utf8();
    const auto result=hcsr_process_capture_memory(state->runtime,{directory.get_data(),size_t(directory.length())},p_timeout_seconds);
    if(result==HCSR_UNSUPPORTED)return ERR_UNAVAILABLE;
    if(result==HCSR_BUSY)return ERR_BUSY;
    return result==HCSR_OK?OK:ERR_INVALID_DATA;
}
