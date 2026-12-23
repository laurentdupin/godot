/**************************************************************************/
/*  html_surface_backend.h                                                */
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

#pragma once

#include "../bridge/html_frame_types.h"
#include "../html_document.h"
#include "../html_texture.h"
#include "servers/rendering/canvas_render_target_preparation.h"

enum HTMLSurfaceMouseButton {
	HTML_SURFACE_MOUSE_BUTTON_NONE,
	HTML_SURFACE_MOUSE_BUTTON_LEFT,
	HTML_SURFACE_MOUSE_BUTTON_MIDDLE,
	HTML_SURFACE_MOUSE_BUTTON_RIGHT,
};

enum HTMLSurfaceInputKey {
	HTML_SURFACE_INPUT_KEY_UNKNOWN,
	HTML_SURFACE_INPUT_KEY_BACKSPACE,
	HTML_SURFACE_INPUT_KEY_TAB,
	HTML_SURFACE_INPUT_KEY_ENTER,
	HTML_SURFACE_INPUT_KEY_DELETE,
	HTML_SURFACE_INPUT_KEY_A,
};

enum HTMLSurfaceInputModifier {
	HTML_SURFACE_INPUT_MODIFIER_SHIFT = 1 << 0,
	HTML_SURFACE_INPUT_MODIFIER_CONTROL = 1 << 1,
	HTML_SURFACE_INPUT_MODIFIER_ALT = 1 << 2,
	HTML_SURFACE_INPUT_MODIFIER_META = 1 << 3,
	HTML_SURFACE_INPUT_MODIFIER_LEFT_BUTTON_DOWN = 1 << 6,
	HTML_SURFACE_INPUT_MODIFIER_MIDDLE_BUTTON_DOWN = 1 << 7,
	HTML_SURFACE_INPUT_MODIFIER_RIGHT_BUTTON_DOWN = 1 << 8,
};

struct HTMLPendingOutputState {
	bool presentation_changed = false;
	bool producer_blocked = false;
	bool retirement_pending = false;
};

class HTMLSurfaceBackend {
public:
	virtual ~HTMLSurfaceBackend() {}

	virtual void mark_document_dirty() {}
	virtual void set_size(const Size2i &p_size) = 0;
	virtual void set_device_scale_factor(float p_device_scale_factor) {}
	virtual void set_physical_size(const Size2i &p_physical_size) {}
	virtual void set_viewport_configuration(const Size2i &p_size, float p_device_scale_factor, const Size2i &p_physical_size) {
		set_size(p_size);
		set_device_scale_factor(p_device_scale_factor);
		set_physical_size(p_physical_size);
	}
	virtual void set_document(const Ref<HTMLDocument> &p_document) = 0;
	virtual void set_transparent_background(bool p_transparent_background) = 0;
	virtual void set_background_color(const Color &p_background_color) = 0;
	virtual void set_placeholder_background(const Color &p_color) = 0;
	virtual void set_backdrop_filter_enabled(bool p_enabled) {}
	virtual Error update_compositor(double, bool *r_needs_output, bool *r_needs_begin_frame) {
		if (r_needs_output != nullptr) {
			*r_needs_output = true;
		}
		if (r_needs_begin_frame != nullptr) {
			*r_needs_begin_frame = false;
		}
		return OK;
	}
	virtual void render_placeholder(const String &p_marker) = 0;
	// Hosts call this once at their rendering boundary, after script mutations.
	// Backends without an explicit host-frame contract retain their own scheduler.
	virtual void set_main_presentation_suspended(bool p_suspended) {}
	virtual Error prepare_host_frame(uint64_t p_host_frame, double p_time_seconds) { return OK; }
	// The same boundary when there is no usable document.
	virtual void prepare_without_document() {}
	virtual Dictionary get_frame_synchronization() const { return Dictionary(); }
	virtual Dictionary trim_process_managed_memory() { return Dictionary(); }
	virtual Error capture_process_memory(const String &, int) { return ERR_UNAVAILABLE; }
	virtual Ref<CanvasRenderTargetPreparation> get_canvas_render_target_preparation() const { return Ref<CanvasRenderTargetPreparation>(); }
	virtual bool uses_ordered_backdrop_submission() const { return false; }
	virtual bool poll_pending_output(bool *r_waiting_for_completion = nullptr) {
		if (r_waiting_for_completion != nullptr) {
			*r_waiting_for_completion = false;
		}
		return false;
	}
	virtual HTMLPendingOutputState consume_pending_output_state() {
		HTMLPendingOutputState state;
		state.presentation_changed = poll_pending_output(&state.producer_blocked);
		return state;
	}
	virtual void schedule_retirement_service() {}
	virtual bool has_pending_output() const { return false; }
	virtual bool has_pending_frame_request() const { return false; }
	virtual uint64_t get_last_queued_frame_generation() const { return 0; }
	virtual uint64_t get_active_frame_generation() const { return 0; }
	virtual bool uses_generation_bound_input() const { return false; }
	virtual bool is_begin_frame_requested() const { return false; }
	virtual bool has_terminal_render_failure() const { return false; }
	virtual String get_terminal_render_failure_reason() const { return String(); }
	virtual Error submit_cpu_frame(const HTMLCPUFrame &p_frame) = 0;
	virtual void get_frame_metadata(HTMLFrameMetadata &r_metadata) const = 0;
	virtual void get_gpu_backdrop_frame(HTMLGPUBackdropFrame &r_frame) const { r_frame.clear(); }
	virtual Error mouse_move(const Point2 &, int, bool &r_visual_state_changed) { r_visual_state_changed = true; return ERR_UNAVAILABLE; }
	virtual Error mouse_down(const Point2 &, HTMLSurfaceMouseButton, int, int) { return ERR_UNAVAILABLE; }
	virtual Error mouse_up(const Point2 &, HTMLSurfaceMouseButton, int, int) { return ERR_UNAVAILABLE; }
	virtual void begin_host_input_transaction() {}
	virtual void end_host_input_transaction() {}
	virtual Error pointer_cancel(const Point2 &, int) { return ERR_UNAVAILABLE; }
	virtual Error notify_pointer_leave(const Point2 &, bool, int) { return ERR_UNAVAILABLE; }
	virtual bool is_pointer_cancel_deferred() const { return false; }
	virtual Error begin_scrollbar_interaction(const Point2 &, double, bool &r_consumed) { r_consumed = false; return OK; }
	virtual Error update_scrollbar_interaction(const Point2 &, bool &r_consumed) { r_consumed = false; return OK; }
	virtual Error end_scrollbar_interaction(bool &r_consumed) { r_consumed = false; return OK; }
	virtual bool poll_pointer_event(HTMLPointerEvent &) { return false; }
	virtual Error wheel(const Point2 &, const Vector2 &) { return ERR_UNAVAILABLE; }
	virtual Error key_down(HTMLSurfaceInputKey, int) { return ERR_UNAVAILABLE; }
	virtual Error key_up(HTMLSurfaceInputKey, int) { return ERR_UNAVAILABLE; }
	virtual Error text_input(const String &) { return ERR_UNAVAILABLE; }
	virtual Error copy_selection(String &) { return ERR_UNAVAILABLE; }
	virtual Error paste_text(const String &) { return ERR_UNAVAILABLE; }
	virtual Error set_element_text(const StringName &, const String &) { return ERR_UNAVAILABLE; }
	virtual Error apply_element_mutations(const Array &) { return ERR_UNAVAILABLE; }
	virtual uint64_t preload_page(const String &) { return 0; }
	virtual Error unload_page(uint64_t) { return ERR_UNAVAILABLE; }
	virtual Error set_element_inner_html_with_preload(const StringName &p_id, const String &p_html, uint64_t) { return set_element_inner_html(p_id, p_html); }
	virtual Error set_element_inner_html(const StringName &, const String &) { return ERR_UNAVAILABLE; }
	virtual Error set_body_inner_html(const String &) { return ERR_UNAVAILABLE; }
	virtual Error set_element_attribute(const StringName &, const StringName &, const String &) { return ERR_UNAVAILABLE; }
	virtual Error remove_element_attribute(const StringName &, const StringName &) { return ERR_UNAVAILABLE; }
	virtual Error set_element_style(const StringName &, const String &) { return ERR_UNAVAILABLE; }
	virtual Error replace_stylesheet_text(const StringName &, const String &) { return ERR_UNAVAILABLE; }
	virtual Error scroll_element_into_view(const StringName &, const StringName &) { return ERR_UNAVAILABLE; }
	virtual Error set_form_control_value(const StringName &, const String &) { return ERR_UNAVAILABLE; }
	virtual Error set_form_control_checked(const StringName &, bool) { return ERR_UNAVAILABLE; }
	virtual Error focus_element(const StringName &) { return ERR_UNAVAILABLE; }
	virtual Error blur_focused_element() { return ERR_UNAVAILABLE; }
	virtual Error set_text_selection(const StringName &, int, int) { return ERR_UNAVAILABLE; }
	virtual bool get_form_control_state(const StringName &, HTMLFormControlState &) { return false; }
	virtual bool get_element_rect(const StringName &, Rect2 &) const { return false; }
	virtual bool hit_test(const Point2 &, HTMLElementHit &) const { return false; }
	virtual Ref<Texture2D> get_texture() const = 0;
	virtual Ref<HTMLTexture2D> get_html_texture() const = 0;
	virtual uint64_t create_presentation_output(const Size2i &, bool) { return 0; }
	virtual Error resize_presentation_output(uint64_t, const Size2i &) { return ERR_UNAVAILABLE; }
	virtual void destroy_presentation_output(uint64_t) {}
	virtual Ref<Texture2D> get_presentation_output_texture(uint64_t) const { return Ref<Texture2D>(); }
	virtual uint64_t get_presentation_output_generation(uint64_t) const { return 0; }
};
