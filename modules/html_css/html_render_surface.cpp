/**************************************************************************/
/*  html_render_surface.cpp                                               */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "html_render_surface.h"

#include "backend/html_surface_backend_factory.h"

#include "core/math/math_funcs.h"
#include "core/config/engine.h"
#include "servers/rendering/rendering_server.h"
#include "core/object/callable_mp.h"
#include "core/os/os.h"

void HTMLRenderSurface::_ensure_backend() {
	if (backend != nullptr) {
		return;
	}

	backend = html_surface_backend_create(backend_preference);
	ERR_FAIL_NULL(backend);
	_sync_backend_state();
}

void HTMLRenderSurface::_sync_backend_state() {
	ERR_FAIL_NULL(backend);
	Color background_color = document.is_valid() ? document->get_background_color() : Color(0, 0, 0, 0);
	backend->set_viewport_configuration(size, device_scale_factor, physical_size);
	backend->set_document(document);
	backend->set_transparent_background(background_color.a < 1.0);
	backend->set_background_color(background_color);
	backend->set_placeholder_background(placeholder_background);
	backend->set_backdrop_filter_enabled(backdrop_filter_enabled);
	backend->set_main_presentation_suspended(main_presentation_suspended);
	_sync_backend_presentation_outputs();
}

void HTMLRenderSurface::_sync_backend_presentation_outputs() {
	ERR_FAIL_NULL(backend);
	for (KeyValue<uint64_t, PresentationOutputBinding> &entry : presentation_outputs) {
		if (entry.value.backend_output_id != 0) {
			continue;
		}
		entry.value.backend_output_id = backend->create_presentation_output(
				entry.value.size,
				entry.value.mipmaps);
	}
}

void HTMLRenderSurface::_detach_backend_presentation_outputs() {
	for (KeyValue<uint64_t, PresentationOutputBinding> &entry : presentation_outputs) {
		entry.value.backend_output_id = 0;
	}
}

bool HTMLRenderSurface::_fallback_auto_gpu_to_cpu(const String &p_reason) {
	if (backend_preference != HTML_SURFACE_BACKEND_AUTO || backend == nullptr || !backend->has_terminal_render_failure()) {
		return false;
	}

	HTMLSurfaceBackend *fallback_backend = html_surface_backend_create_auto_fallback(
			p_reason.is_empty() ? String("GPU target rendering failed.") : p_reason);
	if (fallback_backend == nullptr) {
		return false;
	}
	_detach_backend_presentation_outputs();
	memdelete(backend);
	backend = fallback_backend;
	_reset_frame_state_notifications();
	_sync_backend_state();
	return true;
}

void HTMLRenderSurface::_document_changed() {
	if (backend != nullptr) {
		backend->mark_document_dirty();
	}
	_sync_backend_state();
	render_now(marker);
}

void HTMLRenderSurface::_notify_changed() const {
	if (!changed_callback.is_valid()) {
		return;
	}

	Variant ret;
	Callable::CallError ce;
	changed_callback.callp(nullptr, 0, ret, ce);
	if (ce.error != Callable::CallError::CALL_OK) {
		ERR_PRINT(vformat("HTML render surface changed callback failed with error %d.", ce.error));
	}
}

void HTMLRenderSurface::_notify_frame_state_changes() {
	ERR_FAIL_NULL(backend);
	const uint64_t queued_generation = backend->get_last_queued_frame_generation();
	const uint64_t active_generation = backend->get_active_frame_generation();
	if (queued_generation != 0 && queued_generation != notified_queued_frame_generation) {
		notified_queued_frame_generation = queued_generation;
		if (frame_queued_callback.is_valid()) {
			const Variant generation = queued_generation;
			const Variant *arguments[] = { &generation };
			Variant ret;
			Callable::CallError ce;
			frame_queued_callback.callp(arguments, 1, ret, ce);
			if (ce.error != Callable::CallError::CALL_OK) {
				ERR_PRINT(vformat("HTML render surface frame-queued callback failed with error %d.", ce.error));
			}
		}
	}
	if (active_generation != 0 && active_generation != notified_active_frame_generation) {
		notified_active_frame_generation = active_generation;
		if (frame_activated_callback.is_valid()) {
			const Variant generation = active_generation;
			const Variant *arguments[] = { &generation };
			Variant ret;
			Callable::CallError ce;
			frame_activated_callback.callp(arguments, 1, ret, ce);
			if (ce.error != Callable::CallError::CALL_OK) {
				ERR_PRINT(vformat("HTML render surface frame-activated callback failed with error %d.", ce.error));
			}
		}
	}
}

void HTMLRenderSurface::_reset_frame_state_notifications() {
	notified_queued_frame_generation = 0;
	notified_active_frame_generation = 0;
}

void HTMLRenderSurface::set_document(const Ref<HTMLDocument> &p_document) {
	if (document == p_document) {
		return;
	}
	if (document.is_valid()) {
		document->disconnect_changed(callable_mp(this, &HTMLRenderSurface::_document_changed));
	}
	document = p_document;
	if (document.is_valid()) {
		document->connect_changed(callable_mp(this, &HTMLRenderSurface::_document_changed));
	}
	_sync_backend_state();
	render_now(marker);
}

Ref<HTMLDocument> HTMLRenderSurface::get_document() const {
	return document;
}

bool HTMLRenderSurface::set_size(const Size2i &p_size) {
	return set_viewport(p_size, device_scale_factor);
}

Size2i HTMLRenderSurface::get_size() const {
	return size;
}

bool HTMLRenderSurface::set_device_scale_factor(float p_device_scale_factor) {
	return set_viewport(size, p_device_scale_factor);
}

float HTMLRenderSurface::get_device_scale_factor() const {
	return device_scale_factor;
}

bool HTMLRenderSurface::set_viewport(const Size2i &p_size, float p_device_scale_factor, bool p_render) {
	const Size2i derived_physical_size(
			MAX(1, (int)Math::round(p_size.x * p_device_scale_factor)),
			MAX(1, (int)Math::round(p_size.y * p_device_scale_factor)));
	return set_viewport(p_size, p_device_scale_factor, derived_physical_size, p_render);
}

bool HTMLRenderSurface::set_viewport(const Size2i &p_size, float p_device_scale_factor, const Size2i &p_physical_size, bool p_render) {
	Size2i new_size = Size2i(MAX(1, p_size.x), MAX(1, p_size.y));
	Size2i new_physical_size = Size2i(MAX(1, p_physical_size.x), MAX(1, p_physical_size.y));
	float new_device_scale_factor = p_device_scale_factor;
	if (!Math::is_finite(new_device_scale_factor) || new_device_scale_factor <= 0.0f) {
		new_device_scale_factor = 1.0f;
	}
	new_device_scale_factor = CLAMP(new_device_scale_factor, 0.01f, 8.0f);
	if (size == new_size && physical_size == new_physical_size && Math::is_equal_approx(device_scale_factor, new_device_scale_factor)) {
		return false;
	}
	size = new_size;
	physical_size = new_physical_size;
	device_scale_factor = new_device_scale_factor;
	gpu_backdrop_frame.clear();
	if (backend != nullptr) {
		_sync_backend_state();
	}
	if (p_render) {
		render_now(marker);
	}
	return true;
}

void HTMLRenderSurface::set_placeholder_background(const Color &p_color) {
	if (placeholder_background == p_color) {
		return;
	}
	placeholder_background = p_color;
	_sync_backend_state();
	render_now(marker);
}

void HTMLRenderSurface::set_main_presentation_suspended(bool p_suspended) {
	main_presentation_suspended = p_suspended;
	if (backend) backend->set_main_presentation_suspended(p_suspended);
}

void HTMLRenderSurface::set_backdrop_filter_enabled(bool p_enabled) {
	if (backdrop_filter_enabled == p_enabled) {
		return;
	}
	backdrop_filter_enabled = p_enabled;
	gpu_backdrop_frame.clear();
	if (backend != nullptr) {
		_sync_backend_state();
	}
	render_now(marker);
}

bool HTMLRenderSurface::is_backdrop_filter_enabled() const {
	return backdrop_filter_enabled;
}

void HTMLRenderSurface::set_backend_preference(HTMLSurfaceBackendPreference p_backend_preference) {
	ERR_FAIL_INDEX((int)p_backend_preference, 6);
	if (backend_preference == p_backend_preference) {
		return;
	}
	if (html_surface_backend_can_reuse(backend_preference, p_backend_preference, backend)) {
		backend_preference = p_backend_preference;
		return;
	}
	backend_preference = p_backend_preference;
	if (backend != nullptr) {
		_detach_backend_presentation_outputs();
		memdelete(backend);
		backend = nullptr;
		_reset_frame_state_notifications();
	}
	render_now(marker);
}

HTMLSurfaceBackendPreference HTMLRenderSurface::get_backend_preference() const {
	return backend_preference;
}

void HTMLRenderSurface::set_changed_callback(const Callable &p_callback) {
	changed_callback = p_callback;
}

void HTMLRenderSurface::set_frame_queued_callback(const Callable &p_callback) {
	frame_queued_callback = p_callback;
}

void HTMLRenderSurface::set_frame_activated_callback(const Callable &p_callback) {
	frame_activated_callback = p_callback;
}

uint64_t HTMLRenderSurface::get_last_queued_frame_generation() const {
	return backend != nullptr ? backend->get_last_queued_frame_generation() : 0;
}

uint64_t HTMLRenderSurface::get_active_frame_generation() const {
	return backend != nullptr ? backend->get_active_frame_generation() : 0;
}

bool HTMLRenderSurface::uses_generation_bound_input() const {
	return backend != nullptr && backend->uses_generation_bound_input();
}

Error HTMLRenderSurface::update_compositor(double p_timeline_time_seconds, bool *r_needs_output, bool *r_needs_begin_frame) {
	_ensure_backend();
	bool needs_output = true;
	bool needs_begin_frame = false;
	Error err = backend->update_compositor(p_timeline_time_seconds, &needs_output, &needs_begin_frame);
	ERR_FAIL_COND_V(err != OK, err);

	backend->get_frame_metadata(frame_metadata);
	backend->get_gpu_backdrop_frame(gpu_backdrop_frame);
	if (r_needs_output != nullptr) {
		*r_needs_output = needs_output;
	}
	if (r_needs_begin_frame != nullptr) {
		*r_needs_begin_frame = needs_begin_frame;
	}
	return OK;
}

void HTMLRenderSurface::render_now(const String &p_marker) {
	marker = p_marker;
	_ensure_backend();
	_sync_backend_state();
	backend->render_placeholder(marker);
	if (_fallback_auto_gpu_to_cpu(backend->get_terminal_render_failure_reason())) {
		bool fallback_needs_output = true;
		backend->update_compositor(0.0, &fallback_needs_output, nullptr);
		backend->render_placeholder(marker);
	}
	backend->get_frame_metadata(frame_metadata);
	backend->get_gpu_backdrop_frame(gpu_backdrop_frame);
	_notify_changed();
	_notify_frame_state_changes();
}

bool HTMLRenderSurface::poll_pending_output(bool *r_waiting_for_completion) {
	_ensure_backend();
	const bool changed = backend->poll_pending_output(r_waiting_for_completion);
	if (changed) {
		backend->get_frame_metadata(frame_metadata);
		backend->get_gpu_backdrop_frame(gpu_backdrop_frame);
		_notify_changed();
	}
	_notify_frame_state_changes();
	return changed;
}

HTMLPendingOutputState HTMLRenderSurface::consume_pending_output_state() {
	_ensure_backend();
	HTMLPendingOutputState state = backend->consume_pending_output_state();
	if (state.presentation_changed) {
		backend->get_frame_metadata(frame_metadata);
		backend->get_gpu_backdrop_frame(gpu_backdrop_frame);
		_notify_changed();
	}
	_notify_frame_state_changes();
	return state;
}

void HTMLRenderSurface::schedule_retirement_service() {
	_ensure_backend();
	backend->schedule_retirement_service();
}

bool HTMLRenderSurface::has_pending_output() const {
	return backend != nullptr && backend->has_pending_output();
}

bool HTMLRenderSurface::has_pending_frame_request() const {
	return backend != nullptr && backend->has_pending_frame_request();
}

bool HTMLRenderSurface::has_terminal_render_failure() const {
	return backend != nullptr && backend->has_terminal_render_failure();
}

String HTMLRenderSurface::get_terminal_render_failure_reason() const {
	return backend != nullptr ? backend->get_terminal_render_failure_reason() : String();
}

bool HTMLRenderSurface::is_begin_frame_requested() const {
	return backend != nullptr && backend->is_begin_frame_requested();
}

Error HTMLRenderSurface::submit_cpu_frame(const HTMLCPUFrame &p_frame, const HTMLFrameMetadata &p_metadata) {
	_ensure_backend();
	Error err = backend->submit_cpu_frame(p_frame);
	ERR_FAIL_COND_V(err != OK, err);

	frame_metadata = p_metadata;
	gpu_backdrop_frame.clear();
	_notify_changed();
	return OK;
}

const HTMLFrameMetadata &HTMLRenderSurface::get_frame_metadata() const {
	return frame_metadata;
}

const HTMLGPUBackdropFrame &HTMLRenderSurface::get_gpu_backdrop_frame() const {
	return gpu_backdrop_frame;
}

const Vector<HTMLBackdropFilterRegion> &HTMLRenderSurface::get_backdrop_filter_regions() const {
	return frame_metadata.backdrop_filter_regions;
}

static Dictionary backdrop_filter_region_to_dictionary(const HTMLBackdropFilterRegion &p_region) {
	Dictionary region;
	region[SNAME("element_id")] = p_region.element_id;
	region[SNAME("bounds")] = p_region.bounds;
	region[SNAME("blur_radius_css_px")] = p_region.blur_radius_css_px;
	region[SNAME("border_radius_top_left")] = p_region.border_radius_top_left;
	region[SNAME("border_radius_top_right")] = p_region.border_radius_top_right;
	region[SNAME("border_radius_bottom_right")] = p_region.border_radius_bottom_right;
	region[SNAME("border_radius_bottom_left")] = p_region.border_radius_bottom_left;
	region[SNAME("opacity")] = p_region.opacity;
	region[SNAME("flags")] = (int64_t)p_region.flags;
	region[SNAME("supported")] = !p_region.has_unsupported_flags();
	Array operations;
	for (const HTMLBackdropFilterOperation &operation : p_region.filter_operations) {
		Dictionary operation_data;
		operation_data[SNAME("type")] = operation.type;
		operation_data[SNAME("amount")] = operation.amount;
		operations.push_back(operation_data);
	}
	region[SNAME("filter_operations")] = operations;
	return region;
}

Array HTMLRenderSurface::describe_backdrop_filter_regions() const {
	Array regions;
	for (const HTMLBackdropFilterRegion &region : get_backdrop_filter_regions()) {
		regions.push_back(backdrop_filter_region_to_dictionary(region));
	}
	if (regions.is_empty()) {
		// Ask for the published frame: hosts that do not poll for output have
		// not copied it yet.
		HTMLGPUBackdropFrame published = gpu_backdrop_frame;
		if (backend != nullptr) {
			backend->get_gpu_backdrop_frame(published);
		}
		for (const HTMLGPUBackdropEffect &effect : published.effects) {
			HTMLBackdropFilterRegion region;
			region.bounds = effect.bounds;
			region.blur_radius_css_px = effect.blur_radius_css_px;
			region.border_radius_top_left = effect.border_radius_top_left;
			region.border_radius_top_right = effect.border_radius_top_right;
			region.border_radius_bottom_right = effect.border_radius_bottom_right;
			region.border_radius_bottom_left = effect.border_radius_bottom_left;
			region.opacity = effect.opacity;
			region.flags = effect.flags;
			region.filter_operations = effect.filter_operations;
			Dictionary item = backdrop_filter_region_to_dictionary(region);
			item["mask_id"] = effect.id;
			regions.push_back(item);
		}
	}
	return regions;
}

const HTMLElementHit *HTMLRenderSurface::find_hit_at(const Point2i &p_position) const {
	return frame_metadata.find_hit_at(p_position);
}

bool HTMLRenderSurface::hit_test(const Point2 &p_position, HTMLElementHit &r_hit) const {
	if (backend != nullptr && backend->hit_test(p_position, r_hit)) {
		return true;
	}

	const HTMLElementHit *hit = frame_metadata.find_hit_at(Point2i(Math::floor(p_position.x), Math::floor(p_position.y)));
	if (hit == nullptr) {
		return false;
	}

	r_hit = *hit;
	return true;
}

Error HTMLRenderSurface::mouse_move(const Point2 &p_position, int p_modifiers, bool &r_visual_state_changed) {
	_ensure_backend();
	return backend->mouse_move(p_position, p_modifiers, r_visual_state_changed);
}

Error HTMLRenderSurface::mouse_down(const Point2 &p_position, HTMLSurfaceMouseButton p_button, int p_modifiers, int p_click_count) {
	_ensure_backend();
	return backend->mouse_down(p_position, p_button, p_modifiers, p_click_count);
}

Error HTMLRenderSurface::mouse_up(const Point2 &p_position, HTMLSurfaceMouseButton p_button, int p_modifiers, int p_click_count) {
	_ensure_backend();
	return backend->mouse_up(p_position, p_button, p_modifiers, p_click_count);
}

void HTMLRenderSurface::begin_host_input_transaction() {
	_ensure_backend();
	backend->begin_host_input_transaction();
}

void HTMLRenderSurface::end_host_input_transaction() {
	_ensure_backend();
	backend->end_host_input_transaction();
}

Error HTMLRenderSurface::pointer_cancel(const Point2 &p_position, int p_pointer_id) {
	_ensure_backend();
	return backend->pointer_cancel(p_position, p_pointer_id);
}

Error HTMLRenderSurface::notify_pointer_leave(const Point2 &p_position, bool p_cancel_pressed_interaction, int p_pointer_id) {
	_ensure_backend();
	return backend->notify_pointer_leave(p_position, p_cancel_pressed_interaction, p_pointer_id);
}

bool HTMLRenderSurface::is_pointer_cancel_deferred() const {
	return backend != nullptr && backend->is_pointer_cancel_deferred();
}

Error HTMLRenderSurface::begin_scrollbar_interaction(const Point2 &p_position, double p_event_time_seconds, bool &r_consumed) {
	_ensure_backend();
	return backend->begin_scrollbar_interaction(p_position, p_event_time_seconds, r_consumed);
}

Error HTMLRenderSurface::update_scrollbar_interaction(const Point2 &p_position, bool &r_consumed) {
	_ensure_backend();
	return backend->update_scrollbar_interaction(p_position, r_consumed);
}

Error HTMLRenderSurface::end_scrollbar_interaction(bool &r_consumed) {
	_ensure_backend();
	return backend->end_scrollbar_interaction(r_consumed);
}

bool HTMLRenderSurface::poll_pointer_event(HTMLPointerEvent &r_event) {
	_ensure_backend();
	return backend->poll_pointer_event(r_event);
}

Error HTMLRenderSurface::wheel(const Point2 &p_position, const Vector2 &p_delta) {
	_ensure_backend();
	return backend->wheel(p_position, p_delta);
}

Error HTMLRenderSurface::key_down(HTMLSurfaceInputKey p_key, int p_modifiers) {
	_ensure_backend();
	return backend->key_down(p_key, p_modifiers);
}

Error HTMLRenderSurface::key_up(HTMLSurfaceInputKey p_key, int p_modifiers) {
	_ensure_backend();
	return backend->key_up(p_key, p_modifiers);
}

Error HTMLRenderSurface::text_input(const String &p_text) {
	_ensure_backend();
	return backend->text_input(p_text);
}

Error HTMLRenderSurface::copy_selection(String &r_text) {
	_ensure_backend();
	return backend->copy_selection(r_text);
}

Error HTMLRenderSurface::paste_text(const String &p_text) {
	_ensure_backend();
	return backend->paste_text(p_text);
}

Error HTMLRenderSurface::set_element_text(const StringName &p_id, const String &p_text) {
	_ensure_backend();
	return backend->set_element_text(p_id, p_text);
}

Error HTMLRenderSurface::apply_element_mutations(const Array &p_mutations) {
	if (p_mutations.is_empty()) {
		return OK;
	}
	_ensure_backend();
	return backend->apply_element_mutations(p_mutations);
}

uint64_t HTMLRenderSurface::preload_page(const String &p_html) {
	_ensure_backend();
	return backend->preload_page(p_html);
}
Error HTMLRenderSurface::unload_page(uint64_t p_preload) {
	_ensure_backend();
	return backend->unload_page(p_preload);
}
Error HTMLRenderSurface::set_element_inner_html_with_preload(const StringName &p_id, const String &p_html_fragment, uint64_t p_preload) {
	_ensure_backend();
	return backend->set_element_inner_html_with_preload(p_id, p_html_fragment, p_preload);
}

Error HTMLRenderSurface::set_element_inner_html(const StringName &p_id, const String &p_html_fragment) {
	_ensure_backend();
	return backend->set_element_inner_html(p_id, p_html_fragment);
}

Error HTMLRenderSurface::set_body_inner_html(const String &p_html_fragment) {
	_ensure_backend();
	return backend->set_body_inner_html(p_html_fragment);
}

Error HTMLRenderSurface::set_element_attribute(const StringName &p_id, const StringName &p_name, const String &p_value) {
	_ensure_backend();
	return backend->set_element_attribute(p_id, p_name, p_value);
}

Error HTMLRenderSurface::remove_element_attribute(const StringName &p_id, const StringName &p_name) {
	_ensure_backend();
	return backend->remove_element_attribute(p_id, p_name);
}

Error HTMLRenderSurface::set_element_style(const StringName &p_id, const String &p_css_text) {
	_ensure_backend();
	return backend->set_element_style(p_id, p_css_text);
}

Error HTMLRenderSurface::replace_stylesheet_text(const StringName &p_style_id, const String &p_css_text) {
	_ensure_backend();
	return backend->replace_stylesheet_text(p_style_id, p_css_text);
}

Error HTMLRenderSurface::scroll_element_into_view(const StringName &p_id, const StringName &p_block_alignment) {
	if (p_id.is_empty() || (p_block_alignment != StringName("start") && p_block_alignment != StringName("center") && p_block_alignment != StringName("end") && p_block_alignment != StringName("nearest"))) {
		return ERR_INVALID_PARAMETER;
	}
	_ensure_backend();
	return backend->scroll_element_into_view(p_id, p_block_alignment);
}

Error HTMLRenderSurface::set_form_control_value(const StringName &p_id, const String &p_value) {
	_ensure_backend();
	return backend->set_form_control_value(p_id, p_value);
}

Error HTMLRenderSurface::set_form_control_checked(const StringName &p_id, bool p_checked) {
	_ensure_backend();
	return backend->set_form_control_checked(p_id, p_checked);
}

Error HTMLRenderSurface::focus_element(const StringName &p_id) {
	_ensure_backend();
	return backend->focus_element(p_id);
}

Error HTMLRenderSurface::blur_focused_element() {
	_ensure_backend();
	return backend->blur_focused_element();
}

Error HTMLRenderSurface::set_text_selection(const StringName &p_id, int p_start, int p_end) {
	_ensure_backend();
	return backend->set_text_selection(p_id, p_start, p_end);
}

bool HTMLRenderSurface::get_element_rect(const StringName &p_id, Rect2 &r_rect) const {
	return backend != nullptr && backend->get_element_rect(p_id, r_rect);
}

bool HTMLRenderSurface::get_form_control_state(const StringName &p_id, HTMLFormControlState &r_state) {
	_ensure_backend();
	return backend->get_form_control_state(p_id, r_state);
}

bool HTMLRenderSurface::is_document_source_valid() const {
	return document.is_null() || document->is_source_valid();
}

Error HTMLRenderSurface::load_asset(const String &p_uri, HTMLAssetResource &r_asset, String *r_error) const {
	return HTMLGodotAssetProvider::load_asset(document, p_uri, r_asset, r_error);
}

Ref<Texture2D> HTMLRenderSurface::get_texture() const {
	return backend != nullptr ? backend->get_texture() : Ref<Texture2D>();
}

Ref<HTMLTexture2D> HTMLRenderSurface::get_html_texture() const {
	return backend != nullptr ? backend->get_html_texture() : Ref<HTMLTexture2D>();
}

uint64_t HTMLRenderSurface::create_presentation_output(const Size2i &p_size, bool p_mipmaps) {
	ERR_FAIL_COND_V(p_size.x <= 0 || p_size.y <= 0, 0);
	const uint64_t output_id = next_presentation_output_id++;
	PresentationOutputBinding binding;
	binding.size = p_size;
	binding.mipmaps = p_mipmaps;
	if (backend != nullptr) {
		binding.backend_output_id = backend->create_presentation_output(
				p_size,
				p_mipmaps);
	}
	presentation_outputs.insert(output_id, binding);
	render_now(marker);
	return output_id;
}

Error HTMLRenderSurface::resize_presentation_output(uint64_t p_output_id, const Size2i &p_size) {
	ERR_FAIL_COND_V(p_size.x <= 0 || p_size.y <= 0, ERR_INVALID_PARAMETER);
	PresentationOutputBinding *binding = presentation_outputs.getptr(p_output_id);
	ERR_FAIL_NULL_V(binding, ERR_DOES_NOT_EXIST);
	if (binding->size == p_size) {
		return OK;
	}
	binding->size = p_size;
	if (backend != nullptr && binding->backend_output_id != 0) {
		const Error error = backend->resize_presentation_output(
				binding->backend_output_id,
				p_size);
		if (error != OK) {
			return error;
		}
	}
	render_now(marker);
	return OK;
}

void HTMLRenderSurface::destroy_presentation_output(uint64_t p_output_id) {
	PresentationOutputBinding *binding = presentation_outputs.getptr(p_output_id);
	if (binding == nullptr) {
		return;
	}
	if (backend != nullptr && binding->backend_output_id != 0) {
		backend->destroy_presentation_output(binding->backend_output_id);
	}
	presentation_outputs.erase(p_output_id);
}

Ref<Texture2D> HTMLRenderSurface::get_presentation_output_texture(uint64_t p_output_id) const {
	const PresentationOutputBinding *binding = presentation_outputs.getptr(p_output_id);
	return backend != nullptr && binding != nullptr && binding->backend_output_id != 0
			? backend->get_presentation_output_texture(binding->backend_output_id)
			: Ref<Texture2D>();
}

uint64_t HTMLRenderSurface::get_presentation_output_generation(uint64_t p_output_id) const {
	const PresentationOutputBinding *binding = presentation_outputs.getptr(p_output_id);
	return backend != nullptr && binding != nullptr && binding->backend_output_id != 0
			? backend->get_presentation_output_generation(binding->backend_output_id)
			: 0;
}

Ref<CanvasRenderTargetPreparation> HTMLRenderSurface::get_canvas_render_target_preparation() const {
	return backend != nullptr ? backend->get_canvas_render_target_preparation() : Ref<CanvasRenderTargetPreparation>();
}

bool HTMLRenderSurface::uses_ordered_backdrop_submission() const {
	return backend != nullptr && backend->uses_ordered_backdrop_submission();
}

Dictionary HTMLRenderSurface::trim_process_managed_memory() {
    return backend != nullptr ? backend->trim_process_managed_memory() : Dictionary();
}

Dictionary HTMLRenderSurface::get_frame_synchronization() const {
	return backend != nullptr ? backend->get_frame_synchronization() : Dictionary();
}

uint64_t HTMLRenderSurface::get_active_host_frame_number() const {
	HTMLFrameMetadata active;
	if (backend != nullptr) backend->get_frame_metadata(active);
	return active.host_frame_number;
}

void HTMLRenderSurface::_prepare_host_frame() {
	if (backend == nullptr) return;
	if (document.is_null() || !document->is_source_valid()) {
		backend->prepare_without_document();
		return;
	}
	const uint64_t host_frame = Engine::get_singleton()->get_process_frames();
	// Every surface samples the same engine-frame instant, even if an earlier
	// surface took a long time to prepare.
	const double time_seconds = (double)Engine::get_singleton()->get_frame_ticks() / 1000000.0;
	const Error error = backend->prepare_host_frame(host_frame, time_seconds);
	if (error != OK) {
		String reason = backend->get_terminal_render_failure_reason();
		if (reason.is_empty()) {
			reason = error_names[error];
		}
		ERR_FAIL_MSG(vformat("HTML preparation failed for Godot frame %d: %s", host_frame, reason));
	}
	_notify_frame_state_changes();
}

HTMLRenderSurface::HTMLRenderSurface() {
#ifdef HTML_CSS_USE_HCSR_NEWEST
	RenderingServer::get_singleton()->connect(SNAME("frame_pre_draw"), callable_mp(this, &HTMLRenderSurface::_prepare_host_frame));
#endif
	_ensure_backend();
	render_now(marker);
}

HTMLRenderSurface::~HTMLRenderSurface() {
#ifdef HTML_CSS_USE_HCSR_NEWEST
	RenderingServer::get_singleton()->disconnect(SNAME("frame_pre_draw"), callable_mp(this, &HTMLRenderSurface::_prepare_host_frame));
#endif
	gpu_backdrop_frame.clear();
	if (document.is_valid()) {
		document->disconnect_changed(callable_mp(this, &HTMLRenderSurface::_document_changed));
	}
	if (backend != nullptr) {
		_detach_backend_presentation_outputs();
		memdelete(backend);
	}
}

Error HTMLRenderSurface::capture_process_memory(const String &p_directory, int p_timeout_seconds) {
    return backend != nullptr ? backend->capture_process_memory(p_directory, p_timeout_seconds) : ERR_UNCONFIGURED;
}
