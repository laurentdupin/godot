/**************************************************************************/
/*  ecs_script_batch.cpp                                                  */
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

#include "ecs_script_batch.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "scene/3d/mesh_instance_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "scene/resources/3d/world_3d.h"
#include "scene/resources/material.h"
#include "scene/resources/mesh.h"
#include "servers/rendering/rendering_server.h"

static void _write_row(LocalVector<ECSColumn> &p_columns, const ECSBatchVariable &p_variable, int p_row, const Variant &p_value) {
	switch (p_variable.type) {
		case Variant::BOOL:
			p_columns[p_variable.columns[0]].ptr<uint8_t>()[p_row] = (bool)p_value;
			break;
		case Variant::INT:
			p_columns[p_variable.columns[0]].ptr<int64_t>()[p_row] = p_value;
			break;
		case Variant::FLOAT:
			p_columns[p_variable.columns[0]].ptr<double>()[p_row] = p_value;
			break;
		case Variant::VECTOR2: {
			const Vector2 v = p_value;
			for (int i = 0; i < 2; i++) {
				p_columns[p_variable.columns[i]].ptr<float>()[p_row] = v[i];
			}
		} break;
		case Variant::VECTOR3: {
			const Vector3 v = p_value;
			for (int i = 0; i < 3; i++) {
				p_columns[p_variable.columns[i]].ptr<float>()[p_row] = v[i];
			}
		} break;
		default:
			break;
	}
}

static Variant _read_row(LocalVector<ECSColumn> &p_columns, Variant::Type p_type, const int *p_indices, int p_row) {
	switch (p_type) {
		case Variant::BOOL:
			return p_columns[p_indices[0]].ptr<uint8_t>()[p_row] != 0;
		case Variant::INT:
			return p_columns[p_indices[0]].ptr<int64_t>()[p_row];
		case Variant::FLOAT:
			return p_columns[p_indices[0]].ptr<double>()[p_row];
		case Variant::VECTOR2:
			return Vector2(p_columns[p_indices[0]].ptr<float>()[p_row], p_columns[p_indices[1]].ptr<float>()[p_row]);
		case Variant::VECTOR3:
			return Vector3(p_columns[p_indices[0]].ptr<float>()[p_row], p_columns[p_indices[1]].ptr<float>()[p_row], p_columns[p_indices[2]].ptr<float>()[p_row]);
		default:
			return Variant();
	}
}

/* Taking objects over */

void ECSScriptBatch::set_batch_mesh(const Ref<Mesh> &p_mesh, const Ref<Mesh> &p_batch_mesh, const StringName &p_parameter) {
	Replacement replacement;
	replacement.mesh = p_mesh;
	replacement.batch_mesh = p_batch_mesh;
	replacement.parameter = p_parameter;
	replacements.push_back(replacement);
}

bool ECSScriptBatch::_compile() {
	code = ECSBatchCode();
	ECSBatchCompiler compiler;
	if (!compiler.compile(objects, SNAME("_process"), merge, code, failure)) {
		return false;
	}
	position_variable = code.find_variable(SNAME("position"));
	if (position_variable < 0) {
		position_variable = ECSBatchCompiler::add_variable(code, SNAME("position"), -1, Variant::VECTOR3, objects.size());
	}
	rotation_variable = code.find_variable(SNAME("rotation"));
	if (rotation_variable < 0) {
		rotation_variable = ECSBatchCompiler::add_variable(code, SNAME("rotation"), -1, Variant::VECTOR3, objects.size());
	}
	return true;
}

// The batch does the work of all its objects at one point in the frame. That is
// only the same as before if nothing else runs in between.
bool ECSScriptBatch::_check_order() {
	Node *first = static_cast<Node3D *>(objects[0]);
	Node *last = static_cast<Node3D *>(objects[objects.size() - 1]);
	set_process_priority(first->get_process_priority());
	if (first->is_greater_than(this)) {
		first = this;
	} else if (is_greater_than(last)) {
		last = this;
	}
	HashSet<Node *> own;
	for (Object *object : objects) {
		own.insert(static_cast<Node3D *>(object));
	}
	LocalVector<Node *> open;
	open.push_back((Node *)get_tree()->get_root());
	while (!open.is_empty()) {
		Node *node = open[open.size() - 1];
		open.remove_at(open.size() - 1);
		for (int i = 0; i < node->get_child_count(); i++) {
			open.push_back(node->get_child(i));
		}
		if (node == this || own.has(node) || !(node->is_processing() || node->is_processing_internal()) || node->get_process_priority() != get_process_priority()) {
			continue;
		}
		if (node->is_greater_than(first) && last->is_greater_than(node)) {
			failure = vformat("'%s' runs in between the objects, or between them and the batch.", String(node->get_name()));
			return false;
		}
	}
	return true;
}

// Raw pointers to these nodes are kept, so the batch must know when one leaves.
void ECSScriptBatch::_watch(bool p_enabled) {
	const Callable changed = callable_mp(this, &ECSScriptBatch::_object_changed);
	auto watch = [&](Object *p_object, const StringName &p_signal) {
		if (p_enabled) {
			p_object->connect(p_signal, changed);
		} else {
			p_object->disconnect(p_signal, changed);
		}
	};
	for (Object *object : objects) {
		watch(object, SNAME("tree_exiting"));
		watch(object, SNAME("script_changed"));
		watch(object, SNAME("visibility_changed"));
	}
	for (const Follower &follower : followers) {
		watch(follower.node, SNAME("tree_exiting"));
		watch(follower.node, SNAME("visibility_changed"));
	}
	const Callable child_entered = changed.unbind(1);
	auto watch_children = [&](Object *p_object) {
		if (p_enabled) {
			p_object->connect(SNAME("child_entered_tree"), child_entered);
		} else {
			p_object->disconnect(SNAME("child_entered_tree"), child_entered);
		}
	};
	for (Object *object : objects) {
		watch_children(object);
	}
	for (const Follower &follower : followers) {
		watch_children(follower.node);
	}
	const Callable frame = callable_mp(this, &ECSScriptBatch::_before_frame);
	if (p_enabled) {
		RS::get_singleton()->connect(SNAME("frame_pre_draw"), frame);
	} else {
		RS::get_singleton()->disconnect(SNAME("frame_pre_draw"), frame);
	}
}

void ECSScriptBatch::_object_changed() {
	if (active) {
		_stop_with("An object was removed or hidden, or got another script or child. That is not supported yet.");
	}
}

// A batch keeps rotation and scale, which cannot describe a skewed object.
static bool _is_skewed(const Node3D *p_node) {
	const Basis made = Basis::from_euler(p_node->get_rotation(), p_node->get_rotation_order()) * Basis::from_scale(p_node->get_scale());
	return !made.is_equal_approx(p_node->get_basis());
}

bool ECSScriptBatch::take_over(const TypedArray<Node> &p_nodes) {
	release();
	failure = String();
	if (p_nodes.is_empty() || !is_inside_tree()) {
		failure = "There are no nodes, or the batch is not in the scene.";
		return false;
	}

	Node *parent = nullptr;
	Ref<Script> script;
	for (int i = 0; i < p_nodes.size(); i++) {
		Node3D *node = Object::cast_to<Node3D>(p_nodes[i]);
		if (!node || !node->is_inside_tree() || !node->get_script_instance()) {
			failure = "Every object must be a Node3D with a script, inside the scene.";
		} else if (i == 0) {
			parent = node->get_parent();
			script = node->get_script();
			// It expects to hear about every move, and about each turn to process.
			if (node->get_script_instance()->has_method(SNAME("_notification"))) {
				failure = "The script has a '_notification()'.";
			}
		} else if (node->get_parent() != parent || Ref<Script>(node->get_script()) != script) {
			failure = "All objects must share one parent and one script.";
		} else {
			const Node3D *first = static_cast<Node3D *>(objects[0]);
			if (node->is_processing() != first->is_processing() || node->get_process_priority() != first->get_process_priority() || node->get_process_mode() != first->get_process_mode() || node->get_rotation_order() != first->get_rotation_order()) {
				failure = "The objects do not all have the same processing settings and rotation order.";
			}
		}
		if (failure.is_empty() && (node->is_set_as_top_level() || node->is_scale_disabled() || node->is_physics_interpolated_and_enabled() || node->is_processing_internal() || node->get_process_thread_group() != Node::PROCESS_THREAD_GROUP_INHERIT)) {
			failure = "An object is top level, has scaling disabled, or uses physics interpolation, internal processing or its own thread group.";
		}
		if (failure.is_empty() && _is_skewed(node)) {
			failure = "An object is skewed.";
		}
		if (!failure.is_empty()) {
			objects.clear();
			object_ids.clear();
			return false;
		}
		objects.push_back(node);
		object_ids.push_back(node->get_instance_id());
	}

	// The order in which the scene runs them.
	struct ByIndex {
		bool operator()(Object *p_a, Object *p_b) const { return static_cast<Node3D *>(p_a)->get_index() < static_cast<Node3D *>(p_b)->get_index(); }
	};
	objects.sort_custom<ByIndex>();
	for (uint32_t i = 0; i < objects.size(); i++) {
		object_ids[i] = objects[i]->get_instance_id();
	}

	if (!_check_order() || !_compile() || !_prepare_drawing()) {
		_free_drawing();
		followers.clear();
		objects.clear();
		object_ids.clear();
		return false;
	}

	scales.resize(objects.size());
	is_handed_over.resize(objects.size());
	handed_over.clear();
	reference_ids.clear();
	for (int member : code.self_references) {
		reference_ids.push_back(ECSProgram::get_member(objects[0], member)->get_validated_object()->get_instance_id());
	}
	rotation_order = static_cast<Node3D *>(objects[0])->get_rotation_order();
	redone_in_a_row = redone_steps = 0;
	was_processing = static_cast<Node3D *>(objects[0])->is_processing();
	for (uint32_t i = 0; i < objects.size(); i++) {
		is_handed_over[i] = false;
		_pull(i);
		static_cast<Node3D *>(objects[i])->set_process(false);
		_arm(i);
	}
	for (const Follower &follower : followers) {
		follower.node->set_external_values(&values, follower.row, true);
	}
	for (Drawing &drawing : drawings) {
		for (GeometryInstance3D *node : drawing.nodes) {
			RS::get_singleton()->instance_set_scenario(node->get_instance(), RID());
		}
	}
	active = true;
	_watch(true);
	set_process(was_processing);
	_draw_all();
	return true;
}

// Only finds what can be drawn together. Anything else is an error.
static String _find_meshes(Node *p_node, bool p_is_object, LocalVector<MeshInstance3D *> &r_meshes) {
	const StringName type = p_node->get_class_name();
	if (type != SNAME("MeshInstance3D") && type != SNAME("Node3D") && (type != SNAME("Node") || p_node->get_child_count() > 0)) {
		return vformat("An object has a '%s', which cannot be drawn in a batch yet.", type);
	}
	if (!p_is_object && (p_node->get_script_instance() || p_node->is_processing() || p_node->is_processing_internal())) {
		return "A child of an object has its own script or processing.";
	}
	Node3D *node = Object::cast_to<Node3D>(p_node);
	if (node && (!node->is_visible_in_tree() || (!p_is_object && node->is_set_as_top_level()))) {
		return "An object is hidden, or has a top level child.";
	}
	MeshInstance3D *mesh = Object::cast_to<MeshInstance3D>(p_node);
	if (mesh && mesh->get_mesh().is_valid()) {
		bool plain = mesh->get_transparency() == 0.0f && mesh->get_visibility_range_begin() == 0.0f && mesh->get_visibility_range_end() == 0.0f && mesh->get_material_overlay().is_null() && mesh->get_skin().is_null() && mesh->get_blend_shape_count() == 0;
		for (int i = 0; i < mesh->get_surface_override_material_count(); i++) {
			plain = plain && mesh->get_surface_override_material(i).is_null();
		}
		if (!plain) {
			return "A mesh uses transparency, a visibility range, a skin, or its own surface materials, which a batch cannot draw yet.";
		}
		r_meshes.push_back(mesh);
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		const String error = _find_meshes(p_node->get_child(i), false, r_meshes);
		if (!error.is_empty()) {
			return error;
		}
	}
	return String();
}

bool ECSScriptBatch::_prepare_drawing() {
	LocalVector<MeshInstance3D *> meshes;
	for (uint32_t row = 0; row < objects.size(); row++) {
		Node3D *object = static_cast<Node3D *>(objects[row]);
		meshes.clear();
		failure = _find_meshes(object, true, meshes);
		if (!failure.is_empty()) {
			return false;
		}
		if (row == 0) {
			drawings.resize(meshes.size());
		}
		if (meshes.size() != drawings.size()) {
			failure = "The objects do not have the same meshes.";
			return false;
		}
		LocalVector<Node *> open;
		open.push_back(object);
		while (!open.is_empty()) {
			Node *node = open[open.size() - 1];
			open.remove_at(open.size() - 1);
			if (node != object && Object::cast_to<Node3D>(node)) {
				followers.push_back({ Object::cast_to<Node3D>(node), (int)row });
			}
			for (int i = 0; i < node->get_child_count(); i++) {
				open.push_back(node->get_child(i));
			}
		}
		const Transform3D inverse = object->get_global_transform().affine_inverse();
		for (uint32_t i = 0; i < meshes.size(); i++) {
			MeshInstance3D *mesh = meshes[i];
			Drawing &drawing = drawings[i];
			const Transform3D local = mesh == object ? Transform3D() : inverse * mesh->get_global_transform();
			if (row == 0) {
				drawing.part = i;
				drawing.local = local;
				drawing.offset = !local.is_equal_approx(Transform3D());
			} else {
				MeshInstance3D *first = static_cast<MeshInstance3D *>(drawing.nodes[0]);
				if (mesh->get_mesh() != first->get_mesh() || mesh->get_material_override() != first->get_material_override() || mesh->get_layer_mask() != first->get_layer_mask() || mesh->get_cast_shadows_setting() != first->get_cast_shadows_setting() || !local.is_equal_approx(drawing.local)) {
					failure = "The objects do not have the same meshes in the same places.";
					return false;
				}
			}
			drawing.nodes.push_back(mesh);
		}
	}

	RenderingServer *rs = RS::get_singleton();
	Node3D *parent = Object::cast_to<Node3D>(static_cast<Node3D *>(objects[0])->get_parent());
	parent_transform = parent ? parent->get_global_transform() : Transform3D();
	parameters.clear();
	for (Drawing &drawing : drawings) {
		MeshInstance3D *first = static_cast<MeshInstance3D *>(drawing.nodes[0]);
		Ref<Mesh> mesh = first->get_mesh();
		for (const Replacement &replacement : replacements) {
			if (replacement.mesh == mesh) {
				mesh = replacement.batch_mesh;
				drawing.parameter = replacement.parameter;
				break;
			}
		}
		if (drawing.parameter != StringName()) {
			ECSColumn column;
			column.type = ECSValueType::REAL;
			column.data.resize(objects.size() * sizeof(float));
			drawing.parameter_column = parameters.size();
			parameters.push_back(column);
		}
		drawing.aabb = mesh->get_aabb();
		drawing.multimesh = rs->multimesh_create();
		rs->multimesh_allocate_data(drawing.multimesh, objects.size(), RSE::MULTIMESH_TRANSFORM_3D, false, true);
		rs->multimesh_set_mesh(drawing.multimesh, mesh->get_rid());
		drawing.instance = rs->instance_create();
		rs->instance_set_base(drawing.instance, drawing.multimesh);
		rs->instance_set_scenario(drawing.instance, get_world_3d()->get_scenario());
		rs->instance_set_transform(drawing.instance, parent_transform);
		rs->instance_set_layer_mask(drawing.instance, first->get_layer_mask());
		rs->instance_geometry_set_cast_shadows_setting(drawing.instance, (RSE::ShadowCastingSetting)first->get_cast_shadows_setting());
		if (first->get_material_override().is_valid()) {
			rs->instance_geometry_set_material_override(drawing.instance, first->get_material_override()->get_rid());
		}
	}
	return true;
}

void ECSScriptBatch::_free_drawing() {
	for (Drawing &drawing : drawings) {
		if (drawing.instance.is_valid()) {
			RS::get_singleton()->free_rid(drawing.instance);
		}
		if (drawing.multimesh.is_valid()) {
			RS::get_singleton()->free_rid(drawing.multimesh);
		}
	}
	drawings.clear();
}

void ECSScriptBatch::release() {
	if (active) {
		_let_go();
	}
	_enable_pending();
}

void ECSScriptBatch::_let_go() {
	for (uint32_t i = 0; i < objects.size(); i++) {
		_hand_over(i);
	}
	for (const Follower &follower : followers) {
		follower.node->set_external_values(nullptr, -1);
	}
	active = false;
	_watch(false);
	for (Drawing &drawing : drawings) {
		for (GeometryInstance3D *node : drawing.nodes) {
			if (node->is_inside_world()) {
				RS::get_singleton()->instance_set_scenario(node->get_instance(), node->get_world_3d()->get_scenario());
			}
		}
	}
	_free_drawing();
	pending = object_ids;
	objects.clear();
	object_ids.clear();
	followers.clear();
	handed_over.clear();
	code = ECSBatchCode();
}

void ECSScriptBatch::_stop_with(const String &p_reason) {
	_let_go();
	failure = p_reason;
	WARN_PRINT("The batch stopped, so the normal script VM takes over: " + p_reason);
}

void ECSScriptBatch::_enable_pending() {
	if (was_processing) {
		for (const ObjectID &id : pending) {
			if (Node *node = ObjectDB::get_instance<Node>(id)) {
				node->set_process(true);
			}
		}
	}
	pending.clear();
	set_process(false);
}

void ECSScriptBatch::_run_pending(double p_delta) {
	const LocalVector<ObjectID> ids(pending);
	_run_normally(ids, p_delta);
	_enable_pending();
}

/* Handing values over */

void ECSScriptBatch::_pull(int p_row) {
	Node3D *node = static_cast<Node3D *>(objects[p_row]);
	for (const ECSBatchVariable &variable : code.variables) {
		if (variable.member >= 0) {
			_write_row(code.columns, variable, p_row, *ECSProgram::get_member(node, variable.member));
		}
	}
	_write_row(code.columns, code.variables[position_variable], p_row, node->get_position());
	_write_row(code.columns, code.variables[rotation_variable], p_row, node->get_rotation());
	scales[p_row] = node->get_scale();
	for (Drawing &drawing : drawings) {
		if (drawing.parameter_column >= 0) {
			parameters[drawing.parameter_column].ptr<float>()[p_row] = drawing.nodes[p_row]->get_instance_shader_parameter(drawing.parameter);
		}
	}
}

// From now on, any use of the object first calls `_hand_over()`.
void ECSScriptBatch::_arm(int p_row) {
	Node3D *node = static_cast<Node3D *>(objects[p_row]);
	node->set_external_values(&values, p_row);
	ExternalRow &members = static_cast<GDScriptInstance *>(node->get_script_instance())->get_external_row();
	members.owner = &values;
	members.row = p_row;
}

void ECSScriptBatch::_hand_over(int p_row) {
	ERR_FAIL_COND_MSG(!Thread::is_main_thread(), "A node in an ECSScriptBatch can only be used on the main thread.");
	if (is_handed_over[p_row]) {
		return;
	}
	is_handed_over[p_row] = true;
	handed_over.push_back(p_row);

	Node3D *node = static_cast<Node3D *>(objects[p_row]);
	node->set_external_values(nullptr, -1);
	// The script may have been replaced just now. Then its variables are gone.
	ScriptInstance *instance = node->get_script_instance();
	bool same_script = instance && !instance->is_placeholder() && instance->get_language() == GDScriptLanguage::get_singleton();
	if (same_script) {
		ExternalRow &members = static_cast<GDScriptInstance *>(instance)->get_external_row();
		same_script = members.owner == &values;
		members = ExternalRow();
	}
	for (const ECSBatchVariable &variable : code.variables) {
		if (!variable.written) {
			continue;
		}
		const Variant value = _read_row(code.columns, variable.type, variable.columns, p_row);
		if (variable.member < 0) {
			// Compares the bits, because 0.0 and -0.0 are equal but not the same.
			const Vector3 current = node->get(variable.name);
			const Vector3 next = value;
			if (memcmp(&current, &next, sizeof(Vector3)) != 0) {
				node->set(variable.name, value);
			}
		} else if (same_script) {
			*ECSProgram::get_member(node, variable.member) = value;
		}
	}
}

void ECSScriptBatch::Values::stop() {
	batch->_stop_with("Something changed that the batch cannot follow, such as the place of a child or the script itself.");
}

// Before a step. Returns why that is not possible.
String ECSScriptBatch::_take_back() {
	used_outside = handed_over.size();
	if (handed_over.is_empty()) {
		return String();
	}
	for (const ECSBatchVariable &variable : code.variables) {
		if (variable.member >= 0 && ECSProgram::find_member(objects[handed_over[0]], variable.name) != variable.member) {
			return "The script has changed.";
		}
	}
	for (int row : handed_over) {
		const Node3D *node = static_cast<Node3D *>(objects[row]);
		if (node->get_rotation_order() != rotation_order || node->is_set_as_top_level() || node->is_scale_disabled()) {
			return "The rotation order, top level or scale setting of an object has changed.";
		}
		if (_is_skewed(node)) {
			return "An object is skewed.";
		}
		for (uint32_t i = 0; i < reference_ids.size(); i++) {
			Object *value = ECSProgram::get_member(objects[row], code.self_references[i])->get_validated_object();
			if (!value || value->get_instance_id() != reference_ids[i]) {
				return "An object now refers to a different object than the others.";
			}
		}
	}
	for (int row : handed_over) {
		_pull(row);
		_arm(row);
		is_handed_over[row] = false;
	}
	handed_over.clear();
	return String();
}

/* Running */

void ECSScriptBatch::_run_normally(const LocalVector<ObjectID> &p_ids, double p_delta) {
	const Variant delta = p_delta;
	const Variant *arguments[1] = { &delta };
	for (const ObjectID &id : p_ids) {
		// Any call may remove other objects, or pause the scene.
		Node *node = ObjectDB::get_instance<Node>(id);
		if (node && node->is_inside_tree() && node->can_process()) {
			Callable::CallError call_error;
			node->callp(SNAME("_process"), arguments, 1, call_error);
		}
	}
}

// The batch met something it cannot do. Nothing outside of the columns has
// changed yet, so go back to the start of the step and run it normally.
void ECSScriptBatch::_redo(double p_delta) {
	for (uint32_t i = 0; i < backup.size(); i++) {
		if (!backup[i].is_empty()) {
			memcpy(code.columns[i].data.ptr(), backup[i].ptr(), backup[i].size());
		}
	}
	for (uint32_t i = 0; i < objects.size(); i++) {
		_hand_over(i);
	}
	redone_steps++;
	redone_in_a_row++;
	redone_reason = code.program.abandoned_reason;

	const LocalVector<ObjectID> ids(object_ids);
	_run_normally(ids, p_delta);
	if (active && redone_in_a_row >= 10) {
		_stop_with("Every step had to be done again, because " + redone_reason);
	}
	if (!active) {
		_enable_pending(); // This step is already done.
	}
}

void ECSScriptBatch::step(double p_delta) {
	if (!active) {
		_run_pending(p_delta);
		return;
	}
	OS *os = OS::get_singleton();
	uint64_t start = os->get_ticks_usec();
	auto lap = [&](uint64_t &r_usec) {
		const uint64_t now = os->get_ticks_usec();
		r_usec += now - start;
		start = now;
	};
	usec_objects = usec_script = usec_redo = 0;

	// Other scripts may have changed the objects that they used.
	String error = _take_back();
	for (const ECSReference &reference : code.references) {
		Object *holder = ObjectDB::get_instance(reference.holder);
		Object *value = holder ? ECSProgram::get_member(holder, reference.member)->get_validated_object() : nullptr;
		if (!value || value->get_instance_id() != reference.value) {
			error = "A reference that the script follows has changed.";
			break;
		}
	}
	lap(usec_objects);

	const bool ready = error.is_empty() && code.program.begin_step(p_delta, error);
	if (ready && !handed_over.is_empty()) {
		// The step would change values in the columns that are no longer in use.
		error = "Preparing the step used one of the objects.";
	}
	if (!error.is_empty()) {
		_stop_with(error);
		_run_pending(p_delta);
		return;
	}
	if (code.program.can_abandon()) {
		backup.resize(code.columns.size());
		for (const ECSBatchVariable &variable : code.variables) {
			for (int column : variable.columns) {
				if (column >= 0 && variable.written) {
					backup[column] = code.columns[column].data;
				} else if (column >= 0) {
					backup[column].clear();
				}
			}
		}
	}
	const bool finished = code.program.run(code.columns, objects.size());
	lap(usec_script);
	if (!finished) {
		_redo(p_delta);
		lap(usec_redo);
		return;
	}
	redone_in_a_row = 0;

	if (!code.program.end_step(objects, error)) {
		_stop_with(error);
		_enable_pending();
		return;
	}
	lap(usec_objects);
}

// After every script has run and before the frame is rendered, so that nothing
// is drawn one frame late.
void ECSScriptBatch::_before_frame() {
	if (!active) {
		return;
	}
	const uint64_t start = OS::get_singleton()->get_ticks_usec();
	for (int row : handed_over) {
		_pull(row);
	}
	const Node3D *parent = Object::cast_to<Node3D>(static_cast<Node3D *>(objects[0])->get_parent());
	const Transform3D transform = parent ? parent->get_global_transform() : Transform3D();
	if (transform != parent_transform) {
		parent_transform = transform;
		for (Drawing &drawing : drawings) {
			RS::get_singleton()->instance_set_transform(drawing.instance, transform);
		}
	}
	_draw_all();
	usec_drawing = OS::get_singleton()->get_ticks_usec() - start;
}

void ECSScriptBatch::_draw_all() {
	const int rows = objects.size();
	const ECSBatchVariable &position = code.variables[position_variable];
	const ECSBatchVariable &rotation = code.variables[rotation_variable];
	const float *px = code.columns[position.columns[0]].ptr<float>();
	const float *py = code.columns[position.columns[1]].ptr<float>();
	const float *pz = code.columns[position.columns[2]].ptr<float>();
	const float *rx = code.columns[rotation.columns[0]].ptr<float>();
	const float *ry = code.columns[rotation.columns[1]].ptr<float>();
	const float *rz = code.columns[rotation.columns[2]].ptr<float>();
	const EulerOrder order = rotation_order;

	Vector<float> shared;
	for (Drawing &drawing : drawings) {
		Vector<float> buffer;
		if (!drawing.offset && !shared.is_empty()) {
			buffer = shared;
		} else {
			buffer.resize(rows * 16);
			float *out = buffer.ptrw();
			for (int i = 0; i < rows; i++, out += 16) {
				Transform3D transform;
				transform.origin = Vector3(px[i], py[i], pz[i]);
				if (rx[i] == 0.0f && rz[i] == 0.0f && order == EulerOrder::YXZ) {
					// Turning around the vertical axis only, by far the usual case.
					const float sine = Math::sin(ry[i]);
					const float cosine = Math::cos(ry[i]);
					const Vector3 &scale = scales[i];
					transform.basis = Basis(cosine * scale.x, 0, sine * scale.z, 0, scale.y, 0, -sine * scale.x, 0, cosine * scale.z);
				} else {
					transform.basis = Basis::from_euler(Vector3(rx[i], ry[i], rz[i]), order) * Basis::from_scale(scales[i]);
				}
				if (drawing.offset) {
					transform = transform * drawing.local;
				}
				for (int r = 0; r < 3; r++) {
					out[r * 4 + 0] = transform.basis.rows[r][0];
					out[r * 4 + 1] = transform.basis.rows[r][1];
					out[r * 4 + 2] = transform.basis.rows[r][2];
					out[r * 4 + 3] = transform.origin[r];
				}
				out[12] = out[13] = out[14] = out[15] = 0.0f;
			}
			if (!drawing.offset) {
				shared = buffer;
			}
		}
		if (drawing.parameter_column >= 0) {
			const float *values = parameters[drawing.parameter_column].ptr<float>();
			float *out = buffer.ptrw() + 12;
			for (int i = 0; i < rows; i++) {
				out[i * 16] = values[i];
			}
		}

		Vector3 low(px[0], py[0], pz[0]);
		Vector3 high = low;
		float largest = 0.0f;
		for (int i = 0; i < rows; i++) {
			low = low.min(Vector3(px[i], py[i], pz[i]));
			high = high.max(Vector3(px[i], py[i], pz[i]));
			const Vector3 scale = scales[i].abs();
			largest = MAX(largest, MAX(scale.x, MAX(scale.y, scale.z)));
		}
		// Far enough for the mesh in any direction.
		const AABB placed = drawing.local.xform(drawing.aabb);
		const Vector3 reach = placed.position.abs().max(placed.get_end().abs()) * largest;
		const float radius = reach.length();
		RS::get_singleton()->multimesh_set_custom_aabb(drawing.multimesh, AABB(low, high - low).grow(radius));
		RS::get_singleton()->multimesh_set_buffer(drawing.multimesh, buffer);
	}
}

void ECSScriptBatch::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PROCESS:
			if (!active || static_cast<Node3D *>(objects[0])->can_process()) {
				step(get_process_delta_time());
			}
			break;
		case NOTIFICATION_EXIT_TREE:
			release();
			break;
	}
}

/* Reporting */

String ECSScriptBatch::get_report() const {
	if (!active) {
		return "Not running: " + failure;
	}
	const ECSProgram &program = code.program;
	String report = vformat("_process(): %d instructions, %d of them one object at a time, plus %d once per step.\n", program.code.size(), program.ordered_instructions, program.prologue.size());
	for (const String &reason : program.reasons) {
		report += "The step is run normally if an object gets to " + reason + "\n";
	}
	return report;
}

Dictionary ECSScriptBatch::get_timings() const {
	Dictionary result;
	result["objects"] = usec_objects / 1000.0;
	result["script"] = usec_script / 1000.0;
	result["redo"] = usec_redo / 1000.0;
	result["drawing"] = usec_drawing / 1000.0;
	result["used_outside"] = used_outside;
	result["redone_steps"] = redone_steps;
	return result;
}

void ECSScriptBatch::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_batch_mesh", "mesh", "batch_mesh", "parameter"), &ECSScriptBatch::set_batch_mesh);
	ClassDB::bind_method(D_METHOD("take_over", "nodes"), &ECSScriptBatch::take_over);
	ClassDB::bind_method(D_METHOD("release"), &ECSScriptBatch::release);
	ClassDB::bind_method(D_METHOD("step", "delta"), &ECSScriptBatch::step);
	ClassDB::bind_method(D_METHOD("is_active"), &ECSScriptBatch::is_active);
	ClassDB::bind_method(D_METHOD("has_pending"), &ECSScriptBatch::has_pending);
	ClassDB::bind_method(D_METHOD("get_count"), &ECSScriptBatch::get_count);
	ClassDB::bind_method(D_METHOD("get_failure"), &ECSScriptBatch::get_failure);
	ClassDB::bind_method(D_METHOD("get_report"), &ECSScriptBatch::get_report);
	ClassDB::bind_method(D_METHOD("get_timings"), &ECSScriptBatch::get_timings);
	ClassDB::bind_method(D_METHOD("set_merge_smallest", "enabled"), &ECSScriptBatch::set_merge_smallest);
	ClassDB::bind_method(D_METHOD("is_merge_smallest"), &ECSScriptBatch::is_merge_smallest);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "merge_smallest"), "set_merge_smallest", "is_merge_smallest");
}

ECSScriptBatch::~ECSScriptBatch() {
	_free_drawing();
}
