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

#include "core/object/class_db.h"
#include "core/os/os.h"
#include "scene/3d/mesh_instance_3d.h"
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

bool ECSScriptBatch::take_over(const TypedArray<Node> &p_nodes) {
	release();
	failure = String();
	if (p_nodes.is_empty() || !is_inside_tree()) {
		failure = "There are no nodes, or the batch is not in the scene.";
		return false;
	}

	Node *parent = nullptr;
	Ref<Script> script;
	// These would still run on the nodes, which no longer hold the current values.
	const StringName other_functions[] = { "_physics_process", "_input", "_unhandled_input", "_unhandled_key_input", "_shortcut_input" };
	for (int i = 0; i < p_nodes.size(); i++) {
		Node3D *node = Object::cast_to<Node3D>(p_nodes[i]);
		if (!node || !node->is_inside_tree() || !node->get_script_instance()) {
			failure = "Every object must be a Node3D with a script, inside the scene.";
		} else if (i == 0) {
			parent = node->get_parent();
			script = node->get_script();
			for (const StringName &function : other_functions) {
				if (node->get_script_instance()->has_method(function)) {
					failure = vformat("The script also has '%s()'.", function);
				}
			}
		} else if (node->get_parent() != parent || Ref<Script>(node->get_script()) != script) {
			failure = "All objects must share one parent and one script.";
		}
		if (!failure.is_empty()) {
			objects.clear();
			object_ids.clear();
			return false;
		}
		objects.push_back(node);
		object_ids.push_back(node->get_instance_id());
	}

	if (!_compile() || !_prepare_drawing()) {
		_free_drawing();
		objects.clear();
		object_ids.clear();
		return false;
	}

	scales.resize(objects.size());
	is_exposed.resize(objects.size());
	exposed.clear();
	for (uint32_t i = 0; i < objects.size(); i++) {
		is_exposed[i] = false;
		_pull(i);
		static_cast<Node3D *>(objects[i])->set_process(false);
	}
	for (Drawing &drawing : drawings) {
		for (GeometryInstance3D *node : drawing.nodes) {
			RS::get_singleton()->instance_set_scenario(node->get_instance(), RID());
		}
	}
	active = true;
	set_process(true);
	_draw_all();
	return true;
}

static void _find_meshes(Node *p_node, LocalVector<MeshInstance3D *> &r_meshes) {
	MeshInstance3D *mesh = Object::cast_to<MeshInstance3D>(p_node);
	if (mesh && mesh->get_mesh().is_valid()) {
		r_meshes.push_back(mesh);
	}
	for (int i = 0; i < p_node->get_child_count(); i++) {
		_find_meshes(p_node->get_child(i), r_meshes);
	}
}

bool ECSScriptBatch::_prepare_drawing() {
	LocalVector<MeshInstance3D *> meshes;
	for (uint32_t row = 0; row < objects.size(); row++) {
		Node3D *object = static_cast<Node3D *>(objects[row]);
		meshes.clear();
		_find_meshes(object, meshes);
		if (row == 0) {
			drawings.resize(meshes.size());
		}
		if (meshes.size() != drawings.size()) {
			failure = "The objects do not have the same meshes.";
			return false;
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
				if (mesh->get_mesh() != first->get_mesh() || mesh->get_material_override() != first->get_material_override() || !local.is_equal_approx(drawing.local)) {
					failure = "The objects do not have the same meshes in the same places.";
					return false;
				}
			}
			if (mesh != object && mesh->get_script_instance()) {
				failure = "A child of an object has its own script.";
				return false;
			}
			drawing.nodes.push_back(mesh);
		}
	}

	RenderingServer *rs = RS::get_singleton();
	Node3D *parent = Object::cast_to<Node3D>(static_cast<Node3D *>(objects[0])->get_parent());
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
		rs->instance_set_transform(drawing.instance, parent ? parent->get_global_transform() : Transform3D());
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
	if (!active) {
		return;
	}
	sync_to_nodes();
	active = false;
	set_process(false);
	for (uint32_t i = 0; i < objects.size(); i++) {
		Node3D *node = ObjectDB::get_instance<Node3D>(object_ids[i]);
		if (!node) {
			continue;
		}
		node->set_process(true);
		for (Drawing &drawing : drawings) {
			if (node->is_inside_world()) {
				RS::get_singleton()->instance_set_scenario(drawing.nodes[i]->get_instance(), node->get_world_3d()->get_scenario());
			}
		}
	}
	_free_drawing();
	objects.clear();
	object_ids.clear();
	exposed.clear();
	code = ECSBatchCode();
}

void ECSScriptBatch::_stop_with(const String &p_reason) {
	release();
	failure = p_reason;
	WARN_PRINT("The batch stopped, so the normal script VM takes over: " + p_reason);
}

/* Keeping nodes and columns the same */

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

void ECSScriptBatch::_push(int p_row) {
	Node3D *node = static_cast<Node3D *>(objects[p_row]);
	for (const ECSBatchVariable &variable : code.variables) {
		if (!variable.written) {
			continue;
		}
		const Variant value = _read_row(code.columns, variable.type, variable.columns, p_row);
		if (variable.member >= 0) {
			*ECSProgram::get_member(node, variable.member) = value;
		} else if (node->get(variable.name) != value) {
			node->set(variable.name, value);
		}
	}
}

void ECSScriptBatch::_expose(int p_row) {
	if (!is_exposed[p_row]) {
		is_exposed[p_row] = true;
		exposed.push_back(p_row);
	}
}

void ECSScriptBatch::sync_to_nodes() {
	if (!active) {
		return;
	}
	for (int row : exposed) {
		if (ObjectDB::get_instance(object_ids[row])) {
			_pull(row);
		}
	}
	for (uint32_t i = 0; i < objects.size(); i++) {
		if (ObjectDB::get_instance(object_ids[i])) {
			_push(i);
		}
	}
}

bool ECSScriptBatch::_references_changed(int p_row) {
	for (int member : code.self_references) {
		if ((Object *)*ECSProgram::get_member(objects[p_row], member) != (Object *)*ECSProgram::get_member(objects[0], member)) {
			return true;
		}
	}
	return false;
}

/* Running */

Variant ECSScriptBatch::_argument(const ECSRecordedCall::Argument &p_argument, int p_row) {
	if (p_argument.is_self) {
		return objects[p_row];
	}
	if (p_argument.type == Variant::NIL) {
		return ObjectDB::get_instance(p_argument.object);
	}
	return _read_row(code.columns, p_argument.type, p_argument.columns, p_row);
}

void ECSScriptBatch::step(double p_delta) {
	if (!active) {
		return;
	}
	OS *os = OS::get_singleton();
	uint64_t start = os->get_ticks_usec();
	auto lap = [&](uint64_t &r_usec) {
		const uint64_t now = os->get_ticks_usec();
		r_usec += now - start;
		start = now;
	};
	usec_objects = usec_script = usec_apply = usec_calls = usec_drawing = 0;
	last_vm_calls = 0;

	// Other scripts may have changed the objects they can reach.
	for (int row : exposed) {
		if (!ObjectDB::get_instance(object_ids[row])) {
			_stop_with("An object was removed. That is not supported yet.");
			return;
		}
		_pull(row);
		if (_references_changed(row)) {
			_stop_with("An object now refers to a different object than the others.");
			return;
		}
	}
	for (const ECSReference &reference : code.references) {
		Object *holder = ObjectDB::get_instance(reference.holder);
		Object *value = holder ? (Object *)*ECSProgram::get_member(holder, reference.member) : nullptr;
		if (!value || value->get_instance_id() != reference.value) {
			_stop_with("A reference that the script follows has changed.");
			return;
		}
	}
	lap(usec_objects);

	const int rows = objects.size();
	String error;
	for (const ECSRecordedCall &call : code.calls) {
		if (call.mask_column >= 0) {
			LocalVector<uint8_t> &mask = code.columns[call.mask_column].data;
			memset(mask.ptr(), 0, mask.size());
		}
	}
	if (!code.program.begin_step(p_delta, error)) {
		_stop_with(error);
		return;
	}
	code.program.run(code.columns, rows);
	if (code.program.error_line > 0) {
		ERR_PRINT(vformat("Line %d uses an index outside of an array.", code.program.error_line));
	}
	lap(usec_script);

	LocalVector<int> new_exposed;
	for (ECSRecordedCall &call : code.calls) {
		if (!call.compiled) {
			continue;
		}
		if (!call.program.begin_step(p_delta, error)) {
			_stop_with(error);
			return;
		}
		call.program.run(code.columns, rows);
		if (!call.program.end_step(objects, new_exposed, error)) {
			_stop_with(error);
			return;
		}
		if (call.program.error_line > 0) {
			ERR_PRINT(vformat("Line %d uses an index outside of an array.", call.program.error_line));
		}
	}
	lap(usec_apply);

	for (int row : new_exposed) {
		_expose(row);
	}
	for (int row : exposed) {
		_push(row);
	}
	lap(usec_objects);

	// The other calls go through the normal script VM, in scene order.
	LocalVector<const ECSRecordedCall *> vm_calls;
	for (const ECSRecordedCall &call : code.calls) {
		if (!call.compiled) {
			vm_calls.push_back(&call);
		}
	}
	for (int row = 0; row < rows && !vm_calls.is_empty(); row++) {
		for (const ECSRecordedCall *call : vm_calls) {
			if (call->mask_column >= 0 && !code.columns[call->mask_column].data[row]) {
				continue;
			}
			Object *target = ObjectDB::get_instance(call->target);
			if (!target) {
				continue;
			}
			LocalVector<Variant> arguments;
			LocalVector<const Variant *> pointers;
			for (const ECSRecordedCall::Argument &argument : call->arguments) {
				if (argument.is_self && !is_exposed[row]) {
					_expose(row);
					_push(row);
				}
				arguments.push_back(_argument(argument, row));
			}
			for (const Variant &argument : arguments) {
				pointers.push_back(&argument);
			}
			Callable::CallError call_error;
			target->callp(call->method, pointers.ptr(), pointers.size(), call_error);
			last_vm_calls++;
			if (!active) {
				return; // The call released the batch.
			}
		}
	}
	lap(usec_calls);

	_draw_all();
	lap(usec_drawing);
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
	const EulerOrder order = static_cast<Node3D *>(objects[0])->get_rotation_order();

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
		for (int i = 0; i < rows; i++) {
			low = low.min(Vector3(px[i], py[i], pz[i]));
			high = high.max(Vector3(px[i], py[i], pz[i]));
		}
		// Far enough for the mesh in any direction.
		const AABB placed = drawing.local.xform(drawing.aabb);
		const Vector3 reach = placed.position.abs().max(placed.get_end().abs()) * scales[0].abs()[scales[0].abs().max_axis_index()];
		const float radius = reach.length();
		RS::get_singleton()->multimesh_set_custom_aabb(drawing.multimesh, AABB(low, high - low).grow(radius));
		RS::get_singleton()->multimesh_set_buffer(drawing.multimesh, buffer);
	}
}

void ECSScriptBatch::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PROCESS:
			step(get_process_delta_time());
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
	String report = vformat("_process(): %d instructions, plus %d once per step. Values: %d.\n", code.program.code.size(), code.program.prologue.size(), code.program.slots.size());
	for (const ECSRecordedCall &call : code.calls) {
		if (call.compiled) {
			report += vformat("line %d, %s(): recorded, then compiled for the batch. %d instructions, %d of them one object at a time.\n", call.line, call.method, call.program.code.size(), call.program.ordered_instructions);
		} else {
			report += vformat("line %d, %s(): recorded, then run by the normal VM, because %s\n", call.line, call.method, call.reason);
		}
	}
	for (const String &note : code.notes) {
		report += "note: " + note + "\n";
	}
	return report;
}

Dictionary ECSScriptBatch::get_timings() const {
	Dictionary result;
	result["objects"] = usec_objects / 1000.0;
	result["script"] = usec_script / 1000.0;
	result["apply"] = usec_apply / 1000.0;
	result["calls"] = usec_calls / 1000.0;
	result["drawing"] = usec_drawing / 1000.0;
	result["exposed_objects"] = exposed.size();
	result["vm_calls"] = last_vm_calls;
	return result;
}

void ECSScriptBatch::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_batch_mesh", "mesh", "batch_mesh", "parameter"), &ECSScriptBatch::set_batch_mesh);
	ClassDB::bind_method(D_METHOD("take_over", "nodes"), &ECSScriptBatch::take_over);
	ClassDB::bind_method(D_METHOD("release"), &ECSScriptBatch::release);
	ClassDB::bind_method(D_METHOD("sync_to_nodes"), &ECSScriptBatch::sync_to_nodes);
	ClassDB::bind_method(D_METHOD("step", "delta"), &ECSScriptBatch::step);
	ClassDB::bind_method(D_METHOD("is_active"), &ECSScriptBatch::is_active);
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
