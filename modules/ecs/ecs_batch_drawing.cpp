/**************************************************************************/
/*  ecs_batch_drawing.cpp                  */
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
#include "ecs_batch_drawing.h"

#include "core/os/os.h"
#include "scene/3d/mesh_instance_3d.h"
#include "servers/rendering/rendering_server.h"
#include "servers/rendering/shader_types.h"

/* What can be in a batch */

String ECSBatchDrawing::check_node(const Node3D *p_node, bool p_is_below) {
	const StringName type = p_node->get_class_name();
	const bool plain = type == SNAME("Node3D") || type == SNAME("Marker3D");
	// Of these, moving only changes the place where the renderer draws them.
	const bool drawn = type == SNAME("MeshInstance3D") || type == SNAME("OmniLight3D") || type == SNAME("SpotLight3D") || type == SNAME("Sprite3D") || type == SNAME("AnimatedSprite3D") || type == SNAME("Label3D");
	if (!plain && !drawn) {
		return vformat("A '%s' must notice every move, which is not supported yet.", type);
	}
	if ((plain && p_node->is_transform_notification_enabled()) || p_node->is_local_transform_notification_enabled() || (p_node->get_script_instance() && p_node->get_script_instance()->has_method(SNAME("_notification")))) {
		return vformat("'%s' has a script with '_notification()', or asked to hear about every move.", String(p_node->get_name()));
	}
	// It could be in a batch itself, but a node can only belong to one.
	if (p_is_below && p_node->is_processing()) {
		return vformat("'%s', which is below it, has its own '_process()'.", String(p_node->get_name()));
	}
	const bool light = type == SNAME("OmniLight3D") || type == SNAME("SpotLight3D");
	if (p_is_below && p_node->get_process_thread_group() != Node::PROCESS_THREAD_GROUP_INHERIT) {
		return vformat("'%s' has its own thread group.", String(p_node->get_name()));
	}
	if (p_node->is_set_as_top_level() || p_node->is_scale_disabled() != light || p_node->is_physics_interpolated_and_enabled()) {
		return vformat("'%s' is top level, has scaling disabled, or uses physics interpolation.", String(p_node->get_name()));
	}
	return String();
}

String ECSBatchDrawing::find_nodes(Node3D *p_object, LocalVector<Node3D *> &r_followers, LocalVector<ECSDrawnPart> &r_parts) {
	struct Open {
		Node3D *node;
		Transform3D local;
		bool has_offset;
	};
	LocalVector<Open> open;
	open.push_back({ p_object, Transform3D(), false });
	while (!open.is_empty()) {
		const Open current = open[open.size() - 1];
		open.remove_at(open.size() - 1);
		const String error = check_node(current.node, current.node != p_object);
		if (!error.is_empty()) {
			return error;
		}
		if (current.node != p_object) {
			r_followers.push_back(current.node);
		}
		if (VisualInstance3D *visual = Object::cast_to<VisualInstance3D>(current.node)) {
			ECSDrawnPart part;
			part.node = visual;
			part.local = current.local;
			part.has_offset = current.has_offset;
			part.is_unscaled = visual->is_scale_disabled();
			part.visible = visual->is_visible_in_tree();
			r_parts.push_back(part);
		}
		for (int i = current.node->get_child_count() - 1; i >= 0; i--) {
			// Anything that is not a Node3D does not move with the object.
			if (Node3D *child = Object::cast_to<Node3D>(current.node->get_child(i))) {
				if (current.node->is_scale_disabled()) {
					return "Something below a light is not supported yet.";
				}
				const Transform3D place = child->get_transform();
				open.push_back({ child, current.local * place, current.has_offset || place != Transform3D() });
			}
		}
	}
	return String();
}

/* Shaders */

static bool _is_name_character(char32_t p_character) {
	return is_ascii_identifier_char(p_character);
}

static int _find_word(const String &p_code, const String &p_word, int p_from = 0) {
	int at = p_code.find(p_word, p_from);
	while (at >= 0) {
		const int end = at + p_word.length();
		if ((at == 0 || !_is_name_character(p_code[at - 1])) && (end >= p_code.length() || !_is_name_character(p_code[end]))) {
			return at;
		}
		at = p_code.find(p_word, at + 1);
	}
	return -1;
}

static String _without_comments(const String &p_code) {
	String result;
	int from = 0;
	while (from < p_code.length()) {
		const int line = p_code.find("//", from);
		const int block = p_code.find("/*", from);
		if (line < 0 && block < 0) {
			break;
		}
		const bool is_line = block < 0 || (line >= 0 && line < block);
		const int begin = is_line ? line : block;
		result += p_code.substr(from, begin - from) + " ";
		const int end = is_line ? p_code.find("\n", begin) : p_code.find("*/", begin + 2);
		from = end < 0 ? p_code.length() : end + (is_line ? 0 : 2);
	}
	return result + p_code.substr(from);
}

// The place of the body of a function, without its brackets.
static bool _find_body(const String &p_code, const String &p_function, int &r_begin, int &r_end) {
	int at = _find_word(p_code, p_function);
	while (at >= 0) {
		const int bracket = p_code.find("{", at);
		if (bracket < 0) {
			return false;
		}
		if (p_code.substr(at + p_function.length(), bracket - at - p_function.length()).remove_chars(" \t\r\n") == "()" && p_code.substr(0, at).strip_edges().ends_with("void")) {
			int depth = 1;
			for (int i = bracket + 1; i < p_code.length(); i++) {
				depth += p_code[i] == '{' ? 1 : (p_code[i] == '}' ? -1 : 0);
				if (depth == 0) {
					r_begin = bracket + 1;
					r_end = i;
					return true;
				}
			}
			return false;
		}
		at = _find_word(p_code, p_function, at + 1);
	}
	return false;
}

static bool _is_one_of(const String &p_word, const char *const *p_words) {
	for (int i = 0; p_words[i]; i++) {
		if (p_word == p_words[i]) {
			return true;
		}
	}
	return false;
}

// Many meshes at once look the same as one by one, unless the shader depends on
// the order in which they are drawn or on what the renderer knows of each one.
// Only what is known to be safe is accepted. This is the code after the
// preprocessor, so it has no macros or includes. The compiler of Godot only allows
// these words in the main functions, but a function can get them as arguments.
static bool _can_draw_together(const String &p_code) {
	static const char *const safe_words[] = { "TIME", "EXPOSURE", "IN_SHADOW_PASS", "PI", "TAU", "E", "OUTPUT_IS_SRGB", "CLIP_SPACE_FAR", "IS_MULTIVIEW",
		"VERTEX", "NORMAL", "TANGENT", "BINORMAL", "POSITION", "UV", "UV2", "COLOR", "POINT_SIZE", "Z_CLIP_SCALE", "VERTEX_ID", "ROUGHNESS", "CUSTOM0", "CUSTOM1", "CUSTOM2", "CUSTOM3",
		"VIEW_MATRIX", "INV_VIEW_MATRIX", "PROJECTION_MATRIX", "INV_PROJECTION_MATRIX", "MAIN_CAM_INV_VIEW_MATRIX", "VIEWPORT_SIZE", "CAMERA_POSITION_WORLD", "CAMERA_DIRECTION_WORLD", "CAMERA_VISIBLE_LAYERS", "VIEW_INDEX", "VIEW_MONO_LEFT", "VIEW_RIGHT", "EYE_OFFSET",
		"LIGHT_VERTEX", "FRAGCOORD", "FRONT_FACING", "VIEW", "NORMAL_MAP", "NORMAL_MAP_DEPTH", "BENT_NORMAL_MAP", "ALBEDO", "METALLIC", "SPECULAR", "RIM", "RIM_TINT", "CLEARCOAT", "CLEARCOAT_ROUGHNESS", "ANISOTROPY", "ANISOTROPY_FLOW", "BACKLIGHT", "AO", "AO_LIGHT_AFFECT", "EMISSION", "DEPTH", "SCREEN_UV", "POINT_COORD", "FOG", "RADIANCE", "IRRADIANCE",
		"SPECULAR_AMOUNT", "LIGHT", "LIGHT_COLOR", "LIGHT_IS_DIRECTIONAL", "LIGHT_IS_AREA", "LIGHT_AREA_DIFFUSE_MULTIPLIER", "LIGHT_AREA_SPECULAR_MULTIPLIER", "ATTENUATION", "DIFFUSE_LIGHT", "SPECULAR_LIGHT", nullptr };
	// Each object has its own, but only while its vertices are placed.
	static const char *const vertex_words[] = { "MODEL_MATRIX", "MODELVIEW_MATRIX", nullptr };
	static const char *const safe_modes[] = { "blend_mix", "depth_draw_opaque", "depth_draw_always", "depth_test_default", "cull_back", "cull_front", "cull_disabled", "unshaded", "wireframe",
		"diffuse_lambert", "diffuse_lambert_wrap", "diffuse_burley", "diffuse_toon", "specular_schlick_ggx", "specular_toon", "specular_disabled", "skip_vertex_transform", "ensure_correct_normals", "shadows_disabled", "ambient_light_disabled", "vertex_lighting", "fog_disabled", "specular_occlusion_disabled", nullptr };
	for (const char *word : { "stencil_mode", "hint_screen_texture", "hint_depth_texture", "hint_normal_roughness_texture" }) {
		if (_find_word(p_code, word) >= 0) {
			return false;
		}
	}
	if (p_code.contains_char('#')) {
		return false;
	}
	int begin = 0;
	int end = 0;
	if (!_find_body(p_code, "vertex", begin, end)) {
		begin = end = 0;
	}
	for (const KeyValue<StringName, ShaderLanguage::FunctionInfo> &function : ShaderTypes::get_singleton()->get_functions(RSE::SHADER_SPATIAL)) {
		for (const KeyValue<StringName, ShaderLanguage::BuiltInInfo> &word : function.value.built_ins) {
			const String name = word.key;
			if (_is_one_of(name, safe_words)) {
				continue;
			}
			const bool in_vertex = _is_one_of(name, vertex_words);
			for (int at = _find_word(p_code, name); at >= 0; at = _find_word(p_code, name, at + 1)) {
				if (!in_vertex || at < begin || at >= end) {
					return false;
				}
			}
		}
	}
	for (int at = _find_word(p_code, "render_mode"); at >= 0; at = _find_word(p_code, "render_mode", at + 1)) {
		const int from = at + String("render_mode").length();
		for (const String &mode : p_code.substr(from, p_code.find_char(';', from) - from).split(",")) {
			if (!_is_one_of(mode.strip_edges(), safe_modes)) {
				return false;
			}
		}
	}
	return true;
}

// Instance parameters belong to one drawn instance, which now holds all objects.
// So they travel with each object instead. Only for up to four numbers that are
// used directly in the main functions.
static bool _convert_instance_uniforms(String &r_code, LocalVector<StringName> &r_parameters) {
	String set;
	int at = _find_word(r_code, "instance");
	while (at >= 0) {
		const int end = r_code.find(";", at);
		if (end < 0) {
			return false;
		}
		const String declaration = r_code.substr(at, end - at);
		const Vector<String> words = declaration.get_slicec('=', 0).get_slicec(':', 0).replace("\n", " ").replace("\r", " ").replace("\t", " ").split(" ", false);
		if (words.size() != 4 || words[1] != "uniform" || words[2] != "float" || r_parameters.size() == 4) {
			return false;
		}
		set += vformat("\n\t%s = INSTANCE_CUSTOM.%s;", words[3], String("xyzw").substr(r_parameters.size(), 1));
		r_parameters.push_back(words[3]);
		r_code = r_code.substr(0, at) + "varying flat float " + words[3] + r_code.substr(end);
		at = _find_word(r_code, "instance", at + 1);
	}
	for (const StringName &parameter : r_parameters) {
		int count = 0;
		for (int i = _find_word(r_code, parameter); i >= 0; i = _find_word(r_code, parameter, i + 1)) {
			count++;
		}
		count--; // The declaration.
		for (const char *function : { "vertex", "fragment", "light" }) {
			int begin = 0;
			int end = 0;
			if (_find_body(r_code, function, begin, end)) {
				for (int i = _find_word(r_code, parameter, begin); i >= 0 && i < end; i = _find_word(r_code, parameter, i + 1)) {
					count--;
				}
			}
		}
		if (count != 0) {
			return false;
		}
	}
	int begin = 0;
	int end = 0;
	if (_find_body(r_code, "vertex", begin, end)) {
		r_code = r_code.substr(0, begin) + set + r_code.substr(begin);
	} else {
		r_code += "\nvoid vertex() {" + set + "\n}\n";
	}
	return true;
}

// Its shader uses more than the check of the code can judge.
static bool _is_plain(const BaseMaterial3D *base) {
	return base->get_transparency() == BaseMaterial3D::TRANSPARENCY_DISABLED && base->get_blend_mode() == BaseMaterial3D::BLEND_MODE_MIX && base->get_billboard_mode() != BaseMaterial3D::BILLBOARD_PARTICLES && base->get_distance_fade() == BaseMaterial3D::DISTANCE_FADE_DISABLED && base->get_stencil_mode() == BaseMaterial3D::STENCIL_MODE_DISABLED && !base->get_flag(BaseMaterial3D::FLAG_DISABLE_DEPTH_TEST) && !base->get_feature(BaseMaterial3D::FEATURE_REFRACTION) && !base->is_proximity_fade_enabled();
}

bool ECSBatchDrawing::_use_material(Drawing &r_drawing, const Ref<Material> &p_material, bool p_is_only) {
	if (p_material.is_null()) {
		return true;
	}
	const bool is_known = Object::cast_to<StandardMaterial3D>(p_material.ptr()) || Object::cast_to<ORMMaterial3D>(p_material.ptr()) || Object::cast_to<ShaderMaterial>(p_material.ptr());
	const RID shader = p_material->get_shader_rid();
	if (!is_known || shader.is_null() || p_material->get_next_pass().is_valid()) {
		return false;
	}
	const BaseMaterial3D *base = Object::cast_to<BaseMaterial3D>(p_material.ptr());
	if (base) {
		return _is_plain(base);
	}
	String code = _without_comments(RS::get_singleton()->shader_get_code(shader));
	if (code.is_empty() || !_can_draw_together(code)) {
		return false;
	}
	if (_find_word(code, "instance") < 0) {
		return true;
	}
	Ref<ShaderMaterial> material = p_material;
	if (!p_is_only || material.is_null() || !_convert_instance_uniforms(code, r_drawing.parameters)) {
		return false;
	}
	RenderingServer *rs = RS::get_singleton();
	r_drawing.original = material;
	r_drawing.shader = rs->shader_create();
	rs->shader_set_code(r_drawing.shader, code);
	r_drawing.material = rs->material_create();
	rs->material_set_shader(r_drawing.material, r_drawing.shader);
	List<PropertyInfo> uniforms;
	material->get_shader()->get_shader_uniform_list(&uniforms);
	for (const PropertyInfo &uniform : uniforms) {
		r_drawing.uniforms.push_back(String(uniform.name).trim_prefix("shader_parameter/"));
		r_drawing.uniform_values.push_back(Variant());
	}
	List<PropertyInfo> all;
	rs->get_shader_parameter_list(shader, &all);
	uint32_t count = 0;
	for (const PropertyInfo &uniform : all) {
		count += uniform.usage != PROPERTY_USAGE_GROUP && uniform.usage != PROPERTY_USAGE_SUBGROUP;
	}
	if (count != r_drawing.uniforms.size()) {
		return false; // Some textures belong to the shader, not to the material.
	}
	_update_material(r_drawing);
	return true;
}

// The script changes the original material.
void ECSBatchDrawing::_update_material(Drawing &r_drawing) {
	if (r_drawing.original.is_null()) {
		return;
	}
	RenderingServer *rs = RS::get_singleton();
	for (uint32_t i = 0; i < r_drawing.uniforms.size(); i++) {
		const Variant value = r_drawing.original->get_shader_parameter(r_drawing.uniforms[i]);
		if (value == r_drawing.uniform_values[i] && value.get_type() == r_drawing.uniform_values[i].get_type()) {
			continue;
		}
		r_drawing.uniform_values[i] = value;
		if (value.get_type() == Variant::OBJECT) {
			const RID texture = value;
			rs->material_set_param(r_drawing.material, r_drawing.uniforms[i], texture);
		} else {
			rs->material_set_param(r_drawing.material, r_drawing.uniforms[i], value);
		}
	}
	rs->material_set_render_priority(r_drawing.material, r_drawing.original->get_render_priority());
}

/* Taking the drawing over */

LocalVector<ECSBatchDrawing::Drawing::Used> ECSBatchDrawing::_get_used(const Drawing &p_drawing) {
	LocalVector<Drawing::Used> result;
	const int count = p_drawing.material_override.is_valid() ? 1 : p_drawing.mesh->get_surface_count();
	for (int i = 0; i < count; i++) {
		Drawing::Used used;
		used.material = p_drawing.material_override.is_valid() ? p_drawing.material_override : p_drawing.mesh->surface_get_material(i);
		used.is_plain = used.material.is_valid() && used.material->get_next_pass().is_null();
		if (const BaseMaterial3D *base = Object::cast_to<BaseMaterial3D>(used.material.ptr())) {
			used.is_plain = used.is_plain && _is_plain(base);
		} else if (const ShaderMaterial *material = Object::cast_to<ShaderMaterial>(used.material.ptr())) {
			used.shader = material->get_shader();
			used.code = used.shader.is_valid() ? used.shader->get_code() : String();
		}
		result.push_back(used);
	}
	return result;
}

bool ECSBatchDrawing::is_current() const {
	for (const Drawing &drawing : drawings) {
		if (drawing.mesh->get_blend_shape_count() != drawing.blend_shapes) {
			return false;
		}
		const LocalVector<Drawing::Used> now = _get_used(drawing);
		if (now.size() != drawing.used.size()) {
			return false;
		}
		for (uint32_t i = 0; i < now.size(); i++) {
			const Drawing::Used &a = now[i];
			const Drawing::Used &b = drawing.used[i];
			if (a.material != b.material || a.shader != b.shader || a.is_plain != b.is_plain || (a.code.ptr() != b.code.ptr() && a.code != b.code)) {
				return false;
			}
		}
	}
	return true;
}

void ECSBatchDrawing::_prepare(Drawing &r_drawing) {
	r_drawing.used = _get_used(r_drawing);
	r_drawing.blend_shapes = r_drawing.mesh->get_blend_shape_count();
	// The other renderers choose the lights of each instance, so one that holds
	// all objects would miss some.
	const String method = OS::get_singleton()->get_current_rendering_method();
	if (method == "mobile" || method == "gl_compatibility") {
		return;
	}
	const int surfaces = r_drawing.mesh->get_surface_count();
	if (r_drawing.material_override.is_valid()) {
		r_drawing.possible = _use_material(r_drawing, r_drawing.material_override, true);
	} else {
		r_drawing.possible = true;
		for (int i = 0; i < surfaces && r_drawing.possible; i++) {
			r_drawing.possible = _use_material(r_drawing, r_drawing.mesh->surface_get_material(i), surfaces == 1);
		}
	}
}

static bool _is_uniform(const Vector3 &p_scale) {
	return Math::is_equal_approx(p_scale.x, p_scale.y) && Math::is_equal_approx(p_scale.y, p_scale.z);
}

void ECSBatchDrawing::take(LocalVector<ECSDrawnPart> &r_parts, const Vector3 &p_scale, ExternalValues *p_owner, int p_id) {
	for (ECSDrawnPart &part : r_parts) {
		part.drawing = -1;
		part.node->set_drawn_by(p_owner, p_id);
		MeshInstance3D *node = Object::cast_to<MeshInstance3D>(part.node);
		if (!node || node->get_mesh().is_null()) {
			continue;
		}
		bool plain = !node->uses_visibility_parent() && node->get_transparency() == 0.0f && node->get_visibility_range_begin() == 0.0f && node->get_visibility_range_end() == 0.0f && node->get_material_overlay().is_null() && node->get_skin().is_null() && node->get_blend_shape_count() == 0;
		plain = plain && node->get_gi_mode() == GeometryInstance3D::GI_MODE_STATIC && node->get_lod_bias() == 1.0f && node->get_extra_cull_margin() == 0.0f && node->get_custom_aabb() == AABB() && !node->is_ignoring_occlusion_culling() && node->get_sorting_offset() == 0.0f;
		// Normals would be scaled in another way.
		plain = plain && _is_uniform(p_scale) && _is_uniform(part.local.basis.get_scale());
		for (int i = 0; i < node->get_surface_override_material_count(); i++) {
			plain = plain && node->get_surface_override_material(i).is_null();
		}
		if (!plain) {
			continue;
		}
		const RSE::ShadowCastingSetting shadows = (RSE::ShadowCastingSetting)node->get_cast_shadows_setting();
		int found = -1;
		for (uint32_t i = 0; i < drawings.size() && found < 0; i++) {
			const Drawing &drawing = drawings[i];
			if (drawing.mesh == node->get_mesh() && drawing.material_override == node->get_material_override() && drawing.layers == node->get_layer_mask() && drawing.shadows == shadows) {
				found = i;
			}
		}
		if (found < 0) {
			if (drawings.size() >= 64) {
				continue; // Too many different ones to gain anything.
			}
			Drawing drawing;
			drawing.mesh = node->get_mesh();
			drawing.material_override = node->get_material_override();
			drawing.layers = node->get_layer_mask();
			drawing.shadows = shadows;
			_prepare(drawing);
			found = drawings.size();
			drawings.push_back(drawing);
		}
		if (drawings[found].possible) {
			part.drawing = found;
			RS::get_singleton()->instance_set_scenario(part.node->get_instance(), RID());
		}
	}
}

void ECSBatchDrawing::give_back(LocalVector<ECSDrawnPart> &r_parts) {
	for (ECSDrawnPart &part : r_parts) {
		part.node->set_drawn_by(nullptr, -1);
		if (part.drawing >= 0 && part.node->is_inside_world()) {
			RS::get_singleton()->instance_set_scenario(part.node->get_instance(), part.node->get_world_3d()->get_scenario());
		}
	}
	r_parts.clear();
}

void ECSBatchDrawing::read_parameters(LocalVector<ECSDrawnPart> &r_parts) const {
	for (ECSDrawnPart &part : r_parts) {
		if (part.drawing < 0) {
			continue;
		}
		const LocalVector<StringName> &names = drawings[part.drawing].parameters;
		for (uint32_t i = 0; i < names.size(); i++) {
			const GeometryInstance3D *node = static_cast<GeometryInstance3D *>(part.node);
			Variant value = node->get_instance_shader_parameter(names[i]);
			if (value.get_type() == Variant::NIL) {
				value = RS::get_singleton()->instance_geometry_get_shader_parameter_default_value(node->get_instance(), names[i]);
			}
			part.parameters[i] = value;
		}
	}
}

/* Drawing */

void ECSBatchDrawing::clear_entries() {
	own.clear();
	for (Drawing &drawing : drawings) {
		drawing.entries.clear();
		drawing.is_whole = true;
	}
}

void ECSBatchDrawing::add_entry(int p_row, const ECSDrawnPart &p_part) {
	if (p_part.drawing < 0) {
		own.push_back({ p_row, &p_part });
	} else if (p_part.visible) {
		Drawing &drawing = drawings[p_part.drawing];
		drawing.is_whole = drawing.is_whole && !p_part.has_offset && (int)drawing.entries.size() == p_row;
		drawing.entries.push_back({ p_row, &p_part });
	}
}

void ECSBatchDrawing::finish_entries(int p_rows) {
	RenderingServer *rs = RS::get_singleton();
	for (Drawing &drawing : drawings) {
		const int count = drawing.entries.size();
		drawing.is_whole = drawing.is_whole && count == p_rows;
		if (count == 0) {
			if (drawing.instance.is_valid()) {
				rs->free_rid(drawing.instance);
				rs->free_rid(drawing.multimesh);
				drawing.instance = RID();
				drawing.multimesh = RID();
				drawing.capacity = 0;
			}
			continue;
		}
		if (drawing.instance.is_null()) {
			drawing.multimesh = rs->multimesh_create();
			drawing.instance = rs->instance_create();
			rs->instance_set_base(drawing.instance, drawing.multimesh);
			rs->instance_set_scenario(drawing.instance, scenario);
			rs->instance_set_layer_mask(drawing.instance, drawing.layers);
			rs->instance_geometry_set_cast_shadows_setting(drawing.instance, drawing.shadows);
			if (drawing.material.is_valid()) {
				rs->instance_geometry_set_material_override(drawing.instance, drawing.material);
			} else if (drawing.material_override.is_valid()) {
				rs->instance_geometry_set_material_override(drawing.instance, drawing.material_override->get_rid());
			}
		}
		if (count > drawing.capacity || count < drawing.capacity / 4) {
			// Some room, so that objects that come and go do not allocate each time.
			drawing.capacity = drawing.capacity == 0 ? count : count + count / 2;
			rs->multimesh_allocate_data(drawing.multimesh, drawing.capacity, RSE::MULTIMESH_TRANSFORM_3D, false, true);
			rs->multimesh_set_mesh(drawing.multimesh, drawing.mesh->get_rid());
		}
		rs->multimesh_set_visible_instances(drawing.multimesh, count == drawing.capacity ? -1 : count);
	}
}

static Transform3D _get_transform(const float *p_values) {
	return Transform3D(Basis(p_values[0], p_values[1], p_values[2], p_values[4], p_values[5], p_values[6], p_values[8], p_values[9], p_values[10]), Vector3(p_values[3], p_values[7], p_values[11]));
}

void ECSBatchDrawing::draw(const Vector<float> &p_transforms, const AABB &p_places, float p_largest_scale, const Transform3D &p_parent) {
	RenderingServer *rs = RS::get_singleton();
	const float *transforms = p_transforms.ptr();
	for (const Entry &entry : own) {
		Transform3D transform = _get_transform(transforms + entry.row * 16);
		if (entry.part->has_offset) {
			transform = transform * entry.part->local;
		}
		transform = p_parent * transform;
		if (entry.part->is_unscaled) {
			transform.basis.orthonormalize();
		}
		rs->instance_set_transform(entry.part->node->get_instance(), transform);
	}
	for (Drawing &drawing : drawings) {
		const int count = drawing.entries.size();
		if (count == 0) {
			continue;
		}
		_update_material(drawing);
		rs->instance_set_transform(drawing.instance, p_parent);
		Vector<float> buffer;
		float reach = 0.0f;
		const AABB shape = drawing.mesh->get_aabb();
		const int parameters = drawing.parameters.size();
		if (drawing.is_whole && drawing.capacity == count) {
			buffer = p_transforms;
			reach = shape.position.abs().max(shape.get_end().abs()).length();
		} else {
			buffer.resize_initialized(drawing.capacity * 16);
			float *out = buffer.ptrw();
			const ECSDrawnPart *last = nullptr;
			for (const Entry &entry : drawing.entries) {
				const float *from = transforms + entry.row * 16;
				if (entry.part->has_offset) {
					const Transform3D transform = _get_transform(from) * entry.part->local;
					for (int r = 0; r < 3; r++) {
						out[r * 4 + 0] = transform.basis.rows[r][0];
						out[r * 4 + 1] = transform.basis.rows[r][1];
						out[r * 4 + 2] = transform.basis.rows[r][2];
						out[r * 4 + 3] = transform.origin[r];
					}
				} else {
					memcpy(out, from, 12 * sizeof(float));
				}
				if (!last || last->local != entry.part->local) {
					const AABB placed = entry.part->local.xform(shape);
					reach = MAX(reach, (float)placed.position.abs().max(placed.get_end().abs()).length());
					last = entry.part;
				}
				out += 16;
			}
		}
		if (parameters > 0) {
			float *out = buffer.ptrw() + 12;
			for (int i = 0; i < count; i++) {
				memcpy(out + i * 16, drawing.entries[i].part->parameters, parameters * sizeof(float));
			}
		}
		// Far enough for the mesh in any direction.
		rs->multimesh_set_custom_aabb(drawing.multimesh, p_places.grow(reach * p_largest_scale));
		rs->multimesh_set_buffer(drawing.multimesh, buffer);
	}
}

void ECSBatchDrawing::_free(Drawing &r_drawing) {
	for (RID *rid : { &r_drawing.instance, &r_drawing.multimesh, &r_drawing.material, &r_drawing.shader }) {
		if (rid->is_valid()) {
			RS::get_singleton()->free_rid(*rid);
			*rid = RID();
		}
	}
}

void ECSBatchDrawing::clear() {
	for (Drawing &drawing : drawings) {
		_free(drawing);
	}
	drawings.clear();
	own.clear();
}
