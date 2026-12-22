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
#include "scene/resources/3d/world_3d.h"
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

/* Which objects */

// A batch keeps rotation and scale, which cannot describe a skewed object.
static bool _is_skewed(const Node3D *p_node) {
	const Basis made = Basis::from_euler(p_node->get_rotation(), p_node->get_rotation_order()) * Basis::from_scale(p_node->get_scale());
	return !made.is_equal_approx(p_node->get_basis());
}

// The settings of the object itself. They can change while the object has its own values.
static String _check_settings(const Node3D *p_node) {
	if (p_node->is_processing_internal() || p_node->is_set_as_top_level() || p_node->is_scale_disabled() || p_node->is_physics_interpolated_and_enabled() || p_node->get_process_thread_group() != Node::PROCESS_THREAD_GROUP_INHERIT) {
		return "An object is top level, has scaling disabled, or uses physics interpolation, internal processing or its own thread group.";
	}
	return _is_skewed(p_node) ? "An object is skewed." : "";
}

String ECSScriptBatch::check_object(const Node3D *p_node) {
	ScriptInstance *instance = p_node->get_script_instance();
	if (!instance || instance->is_placeholder() || instance->get_language() != GDScriptLanguage::get_singleton()) {
		return "Only nodes with a CGD or GDScript script can be in a batch.";
	}
	const String settings = _check_settings(p_node);
	if (!settings.is_empty()) {
		return settings;
	}
	if (p_node->is_moved_by_parent_batch()) {
		return "It is below an object of another batch.";
	}
	LocalVector<const Node3D *> open;
	open.push_back(p_node);
	while (!open.is_empty()) {
		const Node3D *node = open[open.size() - 1];
		open.remove_at(open.size() - 1);
		const String error = ECSBatchDrawing::check_node(node, node != p_node);
		if (!error.is_empty()) {
			return error;
		}
		for (int i = 0; i < node->get_child_count(); i++) {
			if (const Node3D *child = Object::cast_to<Node3D>(node->get_child(i))) {
				open.push_back(child);
			}
		}
	}
	return String();
}

bool ECSScriptBatch::_is_same_reference(const Node3D *p_node) const {
	for (uint32_t i = 0; i < reference_ids.size(); i++) {
		const Object *value = ECSProgram::get_member(const_cast<Node3D *>(p_node), code.self_references[i])->get_validated_object();
		if (!value || value->get_instance_id() != reference_ids[i]) {
			return false;
		}
	}
	return true;
}

/* Objects that join and leave */

bool ECSScriptBatch::_compile(const LocalVector<Object *> &p_objects) {
	code = ECSBatchCode();
	ECSBatchCompiler compiler;
	if (!compiler.compile(p_objects, SNAME("_process"), merge, code, failure)) {
		return false;
	}
	position_variable = code.find_variable(SNAME("position"));
	if (position_variable < 0) {
		position_variable = ECSBatchCompiler::add_variable(code, SNAME("position"), -1, Variant::VECTOR3, p_objects.size());
	}
	rotation_variable = code.find_variable(SNAME("rotation"));
	if (rotation_variable < 0) {
		rotation_variable = ECSBatchCompiler::add_variable(code, SNAME("rotation"), -1, Variant::VECTOR3, p_objects.size());
	}
	return true;
}

bool ECSScriptBatch::start(const LocalVector<Node3D *> &p_nodes) {
	release();
	failure = String();
	ERR_FAIL_COND_V(p_nodes.is_empty(), false);
	LocalVector<Object *> all;
	for (Node3D *node : p_nodes) {
		all.push_back(node);
	}
	if (!_compile(all)) {
		return false;
	}
	reference_ids.clear();
	for (int member : code.self_references) {
		reference_ids.push_back(ECSProgram::get_member(all[0], member)->get_validated_object()->get_instance_id());
	}
	shared_ids.clear();
	code.get_shared_objects(shared_ids);
	rotation_order = p_nodes[0]->get_rotation_order();
	const Node3D *parent = Object::cast_to<Node3D>(p_nodes[0]->get_parent());
	parent_transform = parent ? parent->get_global_transform() : Transform3D();
	drawing.set_scenario(p_nodes[0]->get_world_3d()->get_scenario());
	redone_in_a_row = redone_steps = steps = 0;
	last_pass = 0;
	active = true;
	RS::get_singleton()->connect(SNAME("frame_pre_draw"), callable_mp(this, &ECSScriptBatch::_before_frame));
	return update(p_nodes);
}

bool ECSScriptBatch::is_same(Node *const *p_nodes, int p_count) const {
	const int count = objects.size();
	if (needs_update() || touched || p_count < count || count == 0) {
		return false;
	}
	for (int i = 0; i < count; i++) {
		if (p_nodes[i] != objects[i]) {
			return false;
		}
	}
	return true;
}

bool ECSScriptBatch::update(const LocalVector<Node3D *> &p_nodes) {
	ERR_FAIL_COND_V(!active, false);
	const uint64_t start = OS::get_singleton()->get_ticks_usec();
	mixed = false;
	bool same = left == 0 && p_nodes.size() == rows.size();
	for (uint32_t i = 0; i < p_nodes.size() && same; i++) {
		same = p_nodes[i] == rows[i].node;
	}
	if (!same) {
		_arrange(p_nodes);
	}
	touched = false;
	usec_update = OS::get_singleton()->get_ticks_usec() - start;
	return active;
}

// Gives every node its row, in this order. Rows of others go away.
void ECSScriptBatch::_arrange(const LocalVector<Node3D *> &p_nodes) {
	LocalVector<int> from; // The old row of each new one, or -1.
	LocalVector<bool> stays;
	stays.resize(rows.size());
	for (bool &E : stays) {
		E = false;
	}
	for (const Node3D *node : p_nodes) {
		const int row = has(node) ? row_of_id[node->get_process_batch_id()] : -1;
		from.push_back(row);
		if (row >= 0) {
			stays[row] = true;
		}
	}
	for (uint32_t i = 0; i < rows.size(); i++) {
		if (!stays[i]) {
			if (rows[i].node) {
				_evict(i, false);
			}
			free_ids.push_back(rows[i].id);
		}
	}
	mixed = false;
	left = 0;

	const int count = p_nodes.size();
	for (ECSColumn &column : code.columns) {
		LocalVector<uint8_t> data;
		const int size = ECSProgram::get_value_size(column.type);
		data.resize((size_t)count * size);
		const uint8_t *old = column.data.ptr();
		auto gather = [&](auto p_type) {
			using T = decltype(p_type);
			T *out = (T *)data.ptr();
			for (int i = 0; i < count; i++) {
				out[i] = from[i] >= 0 ? ((const T *)old)[from[i]] : T(0);
			}
		};
		if (size == 1) {
			gather(uint8_t());
		} else if (size == 4) {
			gather(uint32_t());
		} else {
			gather(uint64_t());
		}
		column.data = std::move(data);
	}
	LocalVector<Row> moved;
	moved.resize(count);
	objects.resize(count);
	handed_over.clear();
	for (int i = 0; i < count; i++) {
		if (from[i] >= 0) {
			moved[i] = std::move(rows[from[i]]);
		} else {
			moved[i].node = p_nodes[i];
			if (free_ids.is_empty()) {
				moved[i].id = row_of_id.size();
				row_of_id.push_back(-1);
			} else {
				moved[i].id = free_ids[free_ids.size() - 1];
				free_ids.resize(free_ids.size() - 1);
			}
		}
		objects[i] = p_nodes[i];
	}
	for (int id : free_ids) {
		row_of_id[id] = -1;
	}
	rows = std::move(moved);
	for (int i = 0; i < count; i++) {
		row_of_id[rows[i].id] = i;
		if (rows[i].handed_over) {
			handed_over.push_back(rows[i].id);
		}
	}
	entries_changed = true;
	String error;
	for (int i = 0; i < count; i++) {
		if (from[i] >= 0) {
			continue;
		}
		if (error.is_empty()) {
			error = _attach(i);
		} else {
			// Never became a part of the batch.
			free_ids.push_back(rows[i].id);
			row_of_id[rows[i].id] = -1;
			rows[i].node = nullptr;
			left++;
		}
	}
	if (!error.is_empty()) {
		_stop_with(error);
	}
}

// Takes over the object of a new row.
String ECSScriptBatch::_attach(int p_row) {
	Row &row = rows[p_row];
	row.node->set_process_batch(&turn, row.id);
	_watch(row, true);
	row.handed_over = true; // Until its values are in the columns.
	handed_over.push_back(row.id);
	if (!_is_same_reference(row.node)) {
		return "The objects do not all refer to the same other object, which is not supported yet.";
	}
	const String error = _look(p_row);
	if (error.is_empty()) {
		_pull(p_row);
		_arm(p_row);
		row.handed_over = false;
		handed_over.resize(handed_over.size() - 1);
	}
	return error;
}

// Finds what is below the object and what is drawn.
String ECSScriptBatch::_look(int p_row) {
	Row &row = rows[p_row];
	row.changed = false;
	entries_changed = true;
	const String error = ECSBatchDrawing::find_nodes(row.node, row.followers, row.parts);
	if (!error.is_empty()) {
		row.followers.clear();
		row.parts.clear();
		return error;
	}
	drawing.take(row.parts, row.node->get_scale(), &values, row.id);
	for (Node3D *follower : row.followers) {
		follower->set_external_values(&values, row.id, true);
	}
	_watch_followers(row, true);
	if (shared_ids.has(row.node->get_instance_id())) {
		return "The script uses one of its own objects.";
	}
	for (const Node3D *follower : row.followers) {
		if (shared_ids.has(follower->get_instance_id())) {
			return "The script uses something below one of its own objects.";
		}
	}
	return String();
}

// Forgets everything below the object. It is drawn normally until the next look.
void ECSScriptBatch::_drop_nodes(Row &r_row) {
	_watch_followers(r_row, false);
	for (Node3D *follower : r_row.followers) {
		follower->set_external_values(nullptr, -1);
	}
	r_row.followers.clear();
	drawing.give_back(r_row.parts);
	entries_changed = true;
}

void ECSScriptBatch::_evict(int p_row, bool p_is_leaving) {
	Row &row = rows[p_row];
	_hand_over(row.id);
	_drop_nodes(row);
	_watch(row, false);
	row.node->set_process_batch(nullptr);
	row.node = nullptr;
	objects[p_row] = nullptr;
	left++;
	mixed = mixed || !p_is_leaving;
}

void ECSScriptBatch::leave(Node3D *p_node) {
	ERR_FAIL_COND(!has(p_node));
	_evict(row_of_id[p_node->get_process_batch_id()], false);
}

void ECSScriptBatch::leave_with(const Node *p_node) {
	for (uint32_t i = 0; i < rows.size(); i++) {
		const Node *node = rows[i].node;
		if (node && (node == p_node || p_node->is_ancestor_of(node) || node->is_ancestor_of(p_node))) {
			_evict(i, false);
		}
	}
}

void ECSScriptBatch::hand_over_all() {
	for (const Row &row : rows) {
		if (row.node) {
			_hand_over(row.id);
		}
	}
}

void ECSScriptBatch::_remove_left() {
	const bool was_mixed = mixed;
	LocalVector<Node3D *> nodes;
	for (const Row &row : rows) {
		if (row.node) {
			nodes.push_back(row.node);
		}
	}
	_arrange(nodes);
	mixed = was_mixed;
}

void ECSScriptBatch::_let_go() {
	for (uint32_t i = 0; i < rows.size(); i++) {
		if (rows[i].node) {
			_evict(i, false);
		}
	}
	if (active) {
		RS::get_singleton()->disconnect(SNAME("frame_pre_draw"), callable_mp(this, &ECSScriptBatch::_before_frame));
	}
	active = false;
	drawing.clear();
	rows.clear();
	objects.clear();
	row_of_id.clear();
	free_ids.clear();
	handed_over.clear();
	left = 0;
	mixed = false;
	asleep.clear();
	code = ECSBatchCode();
}

void ECSScriptBatch::release() {
	_let_go();
}

void ECSScriptBatch::_stop_with(const String &p_reason) {
	stopped_count = get_count();
	_let_go();
	failure = p_reason;
}

/* Noticing changes */

void ECSScriptBatch::_watch(const Row &p_row, bool p_enabled) {
	const Callable leaves = callable_mp(this, &ECSScriptBatch::_object_leaves).bind(p_row.id);
	const Callable script = callable_mp(this, &ECSScriptBatch::_object_changed).bind(p_row.id);
	const Callable changed = callable_mp(this, &ECSScriptBatch::_changed).bind(p_row.id);
	const Callable child = callable_mp(this, &ECSScriptBatch::_child_entered).bind(p_row.id);
	if (p_enabled) {
		p_row.node->connect(SNAME("tree_exiting"), leaves);
		p_row.node->connect(SNAME("script_changed"), script);
		p_row.node->connect(SNAME("visibility_changed"), changed);
		p_row.node->connect(SNAME("child_entered_tree"), child);
	} else {
		p_row.node->disconnect(SNAME("tree_exiting"), leaves);
		p_row.node->disconnect(SNAME("script_changed"), script);
		p_row.node->disconnect(SNAME("visibility_changed"), changed);
		p_row.node->disconnect(SNAME("child_entered_tree"), child);
	}
}

void ECSScriptBatch::_watch_followers(const Row &p_row, bool p_enabled) {
	if (p_row.followers.is_empty()) {
		return;
	}
	const Callable changed = callable_mp(this, &ECSScriptBatch::_changed).bind(p_row.id);
	const Callable child = callable_mp(this, &ECSScriptBatch::_child_entered).bind(p_row.id);
	for (Node3D *node : p_row.followers) {
		if (p_enabled) {
			node->connect(SNAME("tree_exiting"), changed);
			node->connect(SNAME("visibility_changed"), changed);
			node->connect(SNAME("child_entered_tree"), child);
		} else {
			node->disconnect(SNAME("tree_exiting"), changed);
			node->disconnect(SNAME("visibility_changed"), changed);
			node->disconnect(SNAME("child_entered_tree"), child);
		}
	}
}

void ECSScriptBatch::_object_leaves(int p_id) {
	_evict(row_of_id[p_id], true);
}

void ECSScriptBatch::_object_changed(int p_id) {
	_evict(row_of_id[p_id], false);
}

void ECSScriptBatch::_child_entered(Node *p_child, int p_id) {
	if (Object::cast_to<Node3D>(p_child)) {
		_changed(p_id);
	}
}

void ECSScriptBatch::_changed(int p_id) {
	Row &row = rows[row_of_id[p_id]];
	_hand_over(p_id);
	if (!row.changed) {
		row.changed = true;
		_drop_nodes(row);
	}
}

/* Handing values over */

void ECSScriptBatch::_pull(int p_row) {
	Row &row = rows[p_row];
	for (const ECSBatchVariable &variable : code.variables) {
		if (variable.member >= 0) {
			_write_row(code.columns, variable, p_row, *ECSProgram::get_member(row.node, variable.member));
		}
	}
	_write_row(code.columns, code.variables[position_variable], p_row, row.node->get_position());
	_write_row(code.columns, code.variables[rotation_variable], p_row, row.node->get_rotation());
	const Vector3 scale = row.node->get_scale();
	if (scale != row.scale) {
		row.scale = scale;
		// Whether meshes can be drawn together depends on it.
		LocalVector<ECSDrawnPart> parts(row.parts);
		drawing.give_back(row.parts);
		row.parts = parts;
		drawing.take(row.parts, scale, &values, row.id);
		entries_changed = true;
	}
	drawing.read_parameters(row.parts);
}

// From now on, any use of the object first calls `_hand_over()`.
void ECSScriptBatch::_arm(int p_row) {
	const Row &row = rows[p_row];
	row.node->set_external_values(&values, row.id);
	ExternalRow &members = static_cast<GDScriptInstance *>(row.node->get_script_instance())->get_external_row();
	members.owner = &values;
	members.row = row.id;
}

// Nothing in here may run a script, which could change the batch or see an object
// with only a part of its values. So the setters of the engine are called directly,
// and `check_object()` refuses objects that hear about moves.
void ECSScriptBatch::_hand_over(int p_id) {
	const int index = row_of_id[p_id];
	Row &row = rows[index];
	if (row.handed_over) {
		return; // Thread groups get here, see `hand_over_all()`.
	}
	ERR_FAIL_COND_MSG(!Thread::is_main_thread(), "A node in an ECSScene can only be used on the main thread.");
	row.handed_over = true;
	handed_over.push_back(p_id);

	Node3D *node = row.node;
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
		if (variable.written && variable.member >= 0 && same_script) {
			*ECSProgram::get_member(node, variable.member) = _read_row(code.columns, variable.type, variable.columns, index);
		}
	}
	for (int i : { position_variable, rotation_variable }) {
		const ECSBatchVariable &variable = code.variables[i];
		if (!variable.written) {
			continue;
		}
		// Compares the bits, because 0.0 and -0.0 are equal but not the same.
		const Vector3 current = i == position_variable ? node->get_position() : node->get_rotation();
		const Vector3 next = _read_row(code.columns, variable.type, variable.columns, index);
		if (memcmp(&current, &next, sizeof(Vector3)) == 0) {
			continue;
		}
		if (i == position_variable) {
			node->set_position(next);
		} else {
			node->set_rotation(next);
		}
	}
}

// Before a step. Returns why that is not possible.
String ECSScriptBatch::_take_back() {
	used_outside = handed_over.size();
	const Node3D *first = nullptr;
	for (int id : handed_over) {
		const int index = row_of_id[id];
		const Node3D *node = rows[index].node;
		if (!node) {
			continue;
		}
		if (!first) {
			first = node;
			for (const ECSBatchVariable &variable : code.variables) {
				if (variable.member >= 0 && ECSProgram::find_member(rows[index].node, variable.name) != variable.member) {
					return "The script has changed.";
				}
			}
		}
		if (node->get_rotation_order() != rotation_order || node->is_set_as_top_level() || node->is_scale_disabled() || _is_skewed(node) || !_is_same_reference(node) || (rows[index].changed && !_look(index).is_empty())) {
			_evict(index, false);
		}
	}
	return String();
}

/* Running */

bool ECSScriptBatch::_process_node(Node *p_node, uint64_t p_pass, uint32_t &r_count, Node *&r_last) {
	ERR_FAIL_COND_V(!Thread::is_main_thread(), false);
	if (p_pass != last_pass) {
		last_pass = p_pass;
		// Something in between the objects, which did not run when the batch was made,
		// now has a turn after all.
		for (const ObjectID &id : asleep) {
			const Node *node = ObjectDB::get_instance<Node>(id);
			mixed = mixed || (node && node->is_inside_tree() && node->can_process() && (node->is_processing() || node->is_processing_internal()));
		}
		ran_in_pass = _step(test_delta >= 0.0 ? test_delta : p_node->get_process_delta_time());
		if (ran_in_pass && rows[0].node == p_node) {
			r_count = rows.size();
			r_last = rows[r_count - 1].node;
		}
	}
	return ran_in_pass;
}

// The batch met something it cannot do. Nothing outside of the columns has
// changed yet, so go back to the start of the step. The nodes then run normally.
void ECSScriptBatch::_undo() {
	for (uint32_t i = 0; i < backup.size(); i++) {
		if (!backup[i].is_empty()) {
			memcpy(code.columns[i].data.ptr(), backup[i].ptr(), backup[i].size());
		}
	}
	hand_over_all();
	redone_steps++;
	redone_in_a_row++;
	redone_reason = code.program.abandoned_reason;
}

// Returns false when the nodes have to run normally in this step.
bool ECSScriptBatch::_step(double p_delta) {
	if (!active) {
		return false;
	}
	if (redone_in_a_row >= 10) {
		_stop_with("Every step had to be done again, because " + redone_reason);
		return false;
	}
	OS *os = OS::get_singleton();
	uint64_t start = os->get_ticks_usec();
	auto lap = [&](uint64_t &r_usec) {
		const uint64_t now = os->get_ticks_usec();
		r_usec += now - start;
		start = now;
	};
	usec_objects = usec_script = usec_redo = 0;
	steps++;

	// Other scripts may have switched objects off since the scene looked.
	if (touched) {
		for (uint32_t i = 0; i < rows.size(); i++) {
			const Node3D *node = rows[i].node;
			if (node && (!node->is_processing() || !node->can_process())) {
				_evict(i, true); // It has no turn in this step.
			} else if (node && node->is_processing_internal()) {
				_evict(i, false);
			}
		}
	}
	String error = _take_back();
	if (error.is_empty() && mixed) {
		// One that now runs by itself may be in between the others.
		hand_over_all();
		lap(usec_objects);
		return false;
	}
	if (error.is_empty() && left > 0) {
		_remove_left();
		if (!active) {
			return false;
		}
	}
	if (error.is_empty() && rows.is_empty()) {
		return false;
	}
	if (error.is_empty()) {
		for (int id : handed_over) {
			const int row = row_of_id[id];
			_pull(row);
			_arm(row);
			rows[row].handed_over = false;
		}
		handed_over.clear();
	}
	for (const ECSReference &reference : code.references) {
		Object *holder = ObjectDB::get_instance(reference.holder);
		const Variant *member = holder ? ECSProgram::find_same_member(holder, reference.name, reference.member) : nullptr;
		const Object *value = member ? member->get_validated_object() : nullptr;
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
		return false;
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
	if (code.free_column >= 0) {
		LocalVector<uint8_t> &data = code.columns[code.free_column].data;
		memset(data.ptr(), 0, data.size());
	}
	const bool finished = code.program.run(code.columns, rows.size());
	lap(usec_script);
	if (!finished) {
		_undo();
		lap(usec_redo);
		return false;
	}
	redone_in_a_row = 0;

	if (!code.program.end_step(objects, error)) {
		ERR_PRINT("ECSScene: " + error); // Cannot happen, because no script ran since the step began.
	}
	if (code.free_column >= 0) {
		const uint8_t *is_freed = code.columns[code.free_column].ptr<uint8_t>();
		for (uint32_t i = 0; i < rows.size(); i++) {
			if (is_freed[i]) {
				rows[i].node->queue_free();
			}
		}
	}
	lap(usec_objects);
	return true;
}

// After every script has run and before the frame is rendered, so that nothing
// is drawn one frame late.
void ECSScriptBatch::_before_frame() {
	if (!active) {
		return;
	}
	const uint64_t start = OS::get_singleton()->get_ticks_usec();
	for (uint32_t i = 0; i < handed_over.size(); i++) {
		const int index = row_of_id[handed_over[i]];
		const Row &row = rows[index];
		if (!row.node) {
			continue;
		}
		if (!_check_settings(row.node).is_empty() || (row.changed && !_look(index).is_empty())) {
			_evict(index, false); // It draws itself from now on.
		}
	}
	if (left > 0) {
		_remove_left();
	}
	if (!active || rows.is_empty()) {
		drawing.clear_entries();
		drawing.finish_entries(0);
		return;
	}
	for (int id : handed_over) {
		_pull(row_of_id[id]);
	}
	if (!drawing.is_current()) {
		// A mesh or a material changed, so other objects can be drawn together.
		for (Row &row : rows) {
			LocalVector<ECSDrawnPart> parts(row.parts);
			drawing.give_back(row.parts);
			row.parts = parts;
		}
		drawing.clear();
		for (Row &row : rows) {
			drawing.take(row.parts, row.scale, &values, row.id);
			drawing.read_parameters(row.parts);
		}
		entries_changed = true;
	}
	const Node3D *parent = Object::cast_to<Node3D>(rows[0].node->get_parent());
	parent_transform = parent ? parent->get_global_transform() : Transform3D();

	const int count = rows.size();
	if (entries_changed) {
		entries_changed = false;
		drawing.clear_entries();
		for (int i = 0; i < count; i++) {
			for (const ECSDrawnPart &part : rows[i].parts) {
				drawing.add_entry(i, part);
			}
		}
		drawing.finish_entries(count);
	}
	const ECSBatchVariable &position = code.variables[position_variable];
	const ECSBatchVariable &rotation = code.variables[rotation_variable];
	const float *px = code.columns[position.columns[0]].ptr<float>();
	const float *py = code.columns[position.columns[1]].ptr<float>();
	const float *pz = code.columns[position.columns[2]].ptr<float>();
	const float *rx = code.columns[rotation.columns[0]].ptr<float>();
	const float *ry = code.columns[rotation.columns[1]].ptr<float>();
	const float *rz = code.columns[rotation.columns[2]].ptr<float>();
	const EulerOrder order = rotation_order;

	Vector<float> transforms;
	transforms.resize(count * 16);
	float *out = transforms.ptrw();
	Vector3 low(px[0], py[0], pz[0]);
	Vector3 high = low;
	float largest = 0.0f;
	for (int i = 0; i < count; i++, out += 16) {
		const Vector3 &scale = rows[i].scale;
		Basis basis;
		if (rx[i] == 0.0f && rz[i] == 0.0f && order == EulerOrder::YXZ) {
			// Turning around the vertical axis only, by far the usual case.
			const float sine = Math::sin(ry[i]);
			const float cosine = Math::cos(ry[i]);
			basis = Basis(cosine * scale.x, 0, sine * scale.z, 0, scale.y, 0, -sine * scale.x, 0, cosine * scale.z);
		} else {
			basis = Basis::from_euler(Vector3(rx[i], ry[i], rz[i]), order) * Basis::from_scale(scale);
		}
		const Vector3 place(px[i], py[i], pz[i]);
		for (int r = 0; r < 3; r++) {
			out[r * 4 + 0] = basis.rows[r][0];
			out[r * 4 + 1] = basis.rows[r][1];
			out[r * 4 + 2] = basis.rows[r][2];
			out[r * 4 + 3] = place[r];
		}
		out[12] = out[13] = out[14] = out[15] = 0.0f;
		low = low.min(place);
		high = high.max(place);
		largest = MAX(largest, MAX(Math::abs(scale.x), MAX(Math::abs(scale.y), Math::abs(scale.z))));
	}
	drawing.draw(transforms, AABB(low, high - low), largest, parent_transform);
	usec_drawing = OS::get_singleton()->get_ticks_usec() - start;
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
	int together = 0;
	for (const Row &row : rows) {
		for (const ECSDrawnPart &part : row.parts) {
			together += part.drawing >= 0;
		}
	}
	result["drawn_together"] = together;
	result["update"] = usec_update / 1000.0;
	result["used_outside"] = used_outside;
	result["redone_steps"] = redone_steps;
	return result;
}

ECSScriptBatch::ECSScriptBatch() {
	values.batch = this;
	turn.batch = this;
}

ECSScriptBatch::~ECSScriptBatch() {
	_let_go();
}
