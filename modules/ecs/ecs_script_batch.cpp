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
#include "scene/main/scene_tree.h"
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

// Its settings may have changed while it had its own values.
static bool _can_go_on(const Node3D *p_node) {
	return ECSBatchRules::check_settings(p_node, false).is_empty() && ECSBatchRules::check_values(p_node).is_empty();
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
	scripts_version = GDScript::get_recompile_count();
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
	ECSBatchRules::watch(row.node, false, _get_listeners(row.id), true);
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
	ECSBatchRules::watch(row.node, false, _get_listeners(row.id), false);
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

void ECSScriptBatch::hand_over_to_threads() {
	const uint64_t start = OS::get_singleton()->get_ticks_usec();
	const int before = handed_over.size();
	hand_over_all();
	thread_cost.given += (int)handed_over.size() - before;
	thread_cost.usec += OS::get_singleton()->get_ticks_usec() - start;
}

// The code of the batch knows its own scripts. Those below the objects may hear about moves now.
void ECSScriptBatch::_look_at_scripts() {
	if (scripts_version == GDScript::get_recompile_count()) {
		return;
	}
	scripts_version = GDScript::get_recompile_count();
	for (uint32_t i = 0; i < rows.size(); i++) {
		for (const Node3D *node : rows[i].followers) {
			if (ECSBatchRules::hears_moves(node)) {
				_script_below_changed(rows[i].id);
				break;
			}
		}
	}
}

// A few in each step, so that all of them have their turn after a while.
void ECSScriptBatch::check_some() {
	_look_at_scripts();
	for (uint32_t i = 0; active && i < MIN(rows.size(), 16u); i++) {
		const Row &row = rows[next_check++ % rows.size()];
		if (!row.node || row.changed || row.handed_over) {
			continue; // These are checked before the step.
		}
		const String error = ECSBatchRules::check_member(row.node, false);
		if (!error.is_empty()) {
			ERR_PRINT("ECSScene: An object can no longer be in a batch, but nothing told the batch: " + error);
			_changed(row.id);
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

ECSBatchRules::Listeners ECSScriptBatch::_get_listeners(int p_id) {
	ECSBatchRules::Listeners listeners;
	listeners.leaves = callable_mp(this, &ECSScriptBatch::_object_leaves).bind(p_id);
	listeners.runs_alone = callable_mp(this, &ECSScriptBatch::_object_changed).bind(p_id);
	listeners.script_below = callable_mp(this, &ECSScriptBatch::_script_below_changed).bind(p_id);
	listeners.look = callable_mp(this, &ECSScriptBatch::_changed).bind(p_id);
	listeners.child = callable_mp(this, &ECSScriptBatch::_child_entered).bind(p_id);
	return listeners;
}

void ECSScriptBatch::_watch_followers(const Row &p_row, bool p_enabled) {
	if (p_row.followers.is_empty()) {
		return;
	}
	const ECSBatchRules::Listeners listeners = _get_listeners(p_row.id);
	for (Node3D *node : p_row.followers) {
		ECSBatchRules::watch(node, true, listeners, p_enabled);
	}
}

void ECSScriptBatch::_object_leaves(int p_id) {
	_evict(row_of_id[p_id], true);
}

void ECSScriptBatch::_object_changed(int p_id) {
	LocalVector<Node3D *> hearers;
	_get_new_hearers(rows[row_of_id[p_id]], hearers);
	_evict(row_of_id[p_id], false);
	_drop_old_moves(hearers);
}

void ECSScriptBatch::_script_below_changed(int p_id) {
	LocalVector<Node3D *> hearers;
	_get_new_hearers(rows[row_of_id[p_id]], hearers);
	_changed(p_id);
	_drop_old_moves(hearers);
}

// Nodes with a new script that hears about moves. Giving the object its values back
// is no move. In a normal scene, it happened in the last frame, before the script came.
void ECSScriptBatch::_get_new_hearers(const Row &p_row, LocalVector<Node3D *> &r_nodes) const {
	if (!p_row.node->is_inside_tree() || p_row.node->get_tree()->get_transform_flushes() == flushes) {
		return; // It moved just now, and nobody heard about it yet.
	}
	auto add = [&](Node3D *p_node) {
		if (ECSBatchRules::hears_moves(p_node) && !p_node->is_transform_change_pending()) {
			r_nodes.push_back(p_node);
		}
	};
	add(p_row.node);
	for (Node3D *node : p_row.followers) {
		add(node);
	}
}

void ECSScriptBatch::_drop_old_moves(const LocalVector<Node3D *> &p_nodes) {
	for (Node3D *node : p_nodes) {
		if (!node->is_transform_change_pending()) {
			continue;
		}
		node->drop_transform_change();
		if (const VisualInstance3D *drawn = Object::cast_to<VisualInstance3D>(node)) {
			RS::get_singleton()->instance_set_transform(drawn->get_instance(), node->get_global_transform());
		}
	}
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
// and `ECSBatchRules` refuses objects that hear about moves.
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
	for (int id : handed_over) {
		const int index = row_of_id[id];
		const Node3D *node = rows[index].node;
		if (!node) {
			continue;
		}
		if (node->get_rotation_order() != rotation_order || !_can_go_on(node) || !_is_same_reference(node) || (rows[index].changed && !_look(index).is_empty())) {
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
	last_thread_cost = thread_cost;
	thread_cost = ThreadCost();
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
	_look_at_scripts();
	String error = code.has_same_scripts() ? String() : String("A script that the batch was made from has changed.");
	if (error.is_empty()) {
		error = _take_back();
	}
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
	flushes = rows[0].node->get_tree()->get_transform_flushes();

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
		if (!_can_go_on(row.node) || (row.changed && !_look(index).is_empty())) {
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
	result["given_to_threads"] = last_thread_cost.given;
	result["giving_to_threads"] = last_thread_cost.usec / 1000.0;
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
