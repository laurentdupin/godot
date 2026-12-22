/**************************************************************************/
/*  ecs_batch_compiler.cpp                                                */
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

#include "ecs_batch_compiler.h"

#include "core/object/class_db.h"
#include "scene/3d/node_3d.h"

using P = GDScriptParser;

int ECSBatchCode::find_variable(const StringName &p_name) const {
	for (uint32_t i = 0; i < variables.size(); i++) {
		if (variables[i].name == p_name) {
			return i;
		}
	}
	return -1;
}

void ECSBatchCode::get_shared_objects(HashSet<ObjectID> &r_ids) const {
	for (const ECSReference &reference : references) {
		r_ids.insert(reference.holder);
		r_ids.insert(reference.value);
	}
	for (const ECSUniform &uniform : program.uniforms) {
		r_ids.insert(uniform.object);
	}
	for (const ECSSharedValue &shared : program.shared_cells) {
		r_ids.insert(shared.object);
	}
	for (const ECSArray &array : program.arrays) {
		r_ids.insert(array.object);
	}
}

ECSBatchCompiler::~ECSBatchCompiler() {
	for (Script *script : owned_scripts) {
		memdelete(script);
	}
}

void ECSBatchCompiler::_fail(const P::Node *p_node, const String &p_message) {
	if (error.is_empty()) {
		error = vformat("%s:%d: %s", frame && frame->script ? frame->script->path.get_file() : String("?"), p_node ? p_node->start_line : 0, p_message);
	}
}

/* Scripts */

static uint64_t _get_compile_count(const Object *p_script) {
	const GDScript *script = Object::cast_to<GDScript>(p_script);
	return script ? script->get_compile_count() : 0;
}

bool ECSBatchCode::has_same_scripts() const {
	for (const ECSUsedScript &used : used_scripts) {
		if (used.holder.is_valid()) {
			const Object *holder = ObjectDB::get_instance(used.holder);
			if (!holder) {
				return false;
			}
			const Ref<Script> script = holder->get_script();
			if ((script.is_valid() ? script->get_instance_id() : ObjectID()) != used.script) {
				return false;
			}
		}
		if (_get_compile_count(ObjectDB::get_instance(used.script)) != used.compile_count) {
			return false;
		}
	}
	return true;
}

void ECSBatchCompiler::_use_script(Object *p_object) {
	const Ref<GDScript> script = p_object->get_script();
	ECSUsedScript used;
	used.holder = members.has(p_object) ? ObjectID() : p_object->get_instance_id();
	used.script = script.is_valid() ? script->get_instance_id() : ObjectID();
	used.compile_count = _get_compile_count(script.ptr());
	for (const ECSUsedScript &other : batch->used_scripts) {
		if (other.holder == used.holder && other.script == used.script) {
			return;
		}
	}
	batch->used_scripts.push_back(used);
}

ECSBatchCompiler::Script *ECSBatchCompiler::_get_script(Object *p_object, const P::Node *p_node) {
	_use_script(p_object);
	Ref<GDScript> script = p_object->get_script();
	if (script.is_null() || !p_object->get_script_instance() || p_object->get_script_instance()->is_placeholder()) {
		_fail(p_node, "the object has no CGD or GDScript script.");
		return nullptr;
	}
	if (script->get_base().is_valid() || !script->is_root_script()) {
		_fail(p_node, "scripts that extend another script, and inner classes, are not supported yet.");
		return nullptr;
	}
	if (HashMap<ObjectID, Script *>::Iterator found = scripts.find(script->get_instance_id())) {
		return found->value;
	}
	const String path = script->get_script_path();
	Error err = OK;
	Ref<GDScriptParserRef> parser = GDScriptCache::get_parser(path, GDScriptParserRef::FULLY_SOLVED, err);
	if (err != OK || parser.is_null()) {
		_fail(p_node, vformat("cannot read the script '%s'.", path));
		return nullptr;
	}
	// The parser reads the file. The script that runs may be from an older or newer text.
	if (parser->get_source_hash() != script->get_source_hash()) {
		_fail(p_node, vformat("the script '%s' is not the same as its file.", path));
		return nullptr;
	}
	Script *result = memnew(Script);
	result->path = path;
	result->parser = parser;
	result->tree = parser->get_parser()->get_tree();
	scripts[script->get_instance_id()] = result;
	owned_scripts.push_back(result);
	return result;
}

/* Instructions */

int ECSBatchCompiler::_new_slot(ECSValueType p_type) {
	ECSSlot slot;
	slot.type = p_type;
	program->slots.push_back(slot);
	return program->slots.size() - 1;
}

int ECSBatchCompiler::_emit(ECSOp p_op, ECSValueType p_type, int p_a, int p_b, int p_c) {
	ECSInstruction in;
	in.op = p_op;
	in.a = p_a;
	in.b = p_b;
	in.c = p_c;
	in.dst = _new_slot(p_type);
	bool uniform = true;
	for (int slot : { p_a, p_b, p_c }) {
		uniform = uniform && (slot < 0 || program->slots[slot].kind == ECSSlot::UNIFORM);
	}
	if (uniform) {
		program->slots[in.dst].kind = ECSSlot::UNIFORM;
		program->prologue.push_back(in);
	} else {
		program->code.push_back(in);
	}
	return in.dst;
}

void ECSBatchCompiler::_emit_effect(ECSInstruction p_instruction, const P::Node *p_node) {
	p_instruction.line = p_node ? p_node->start_line : 0;
	program->code.push_back(p_instruction);
}

void ECSBatchCompiler::_emit_move(int p_dst, int p_src, int p_mask) {
	ECSInstruction in;
	in.op = ECSOp::MOVE;
	in.dst = p_dst;
	in.a = p_src;
	in.mask = p_mask;
	program->code.push_back(in);
}

int ECSBatchCompiler::_emit_skip(int p_mask) {
	ECSInstruction in;
	in.op = ECSOp::SKIP_IF_NONE;
	in.a = p_mask;
	program->code.push_back(in);
	return program->code.size() - 1;
}

void ECSBatchCompiler::_end_skip(int p_skip) {
	program->code[p_skip].target = program->code.size();
}

int ECSBatchCompiler::_and_mask(int p_mask, int p_condition) {
	return p_mask < 0 ? p_condition : _emit(ECSOp::AND, ECSValueType::BOOL, p_mask, p_condition);
}

int ECSBatchCompiler::_and_not_mask(int p_mask, int p_condition) {
	return p_mask < 0 ? _emit(ECSOp::NOT, ECSValueType::BOOL, p_condition) : _emit(ECSOp::AND_NOT, ECSValueType::BOOL, p_mask, p_condition);
}

int ECSBatchCompiler::_constant(double p_value, int64_t p_int, ECSValueType p_type) {
	const bool integer = p_type == ECSValueType::INT || p_type == ECSValueType::BOOL;
	// The bits, so that 0.0 and -0.0 stay different.
	union {
		double as_float;
		uint64_t as_bits;
	} bits;
	bits.as_float = p_value;
	const String key = itos((int)p_type) + ":" + (integer ? itos(p_int) : String::num_uint64(bits.as_bits));
	if (const int *found = constants.getptr(key)) {
		return *found;
	}
	const int slot = _new_slot(p_type);
	program->slots[slot].kind = ECSSlot::UNIFORM;
	if (integer) {
		program->set_constant_int(slot, p_int);
	} else {
		program->set_constant(slot, p_value);
	}
	constants[key] = slot;
	return slot;
}

bool ECSBatchCompiler::_is_fixed(int p_slot) const {
	return program->slots[p_slot].kind != ECSSlot::COLUMN && program->slots[p_slot].single_write;
}

int ECSBatchCompiler::_to_float(int p_slot) {
	const int result = _emit(ECSOp::REAL_TO_FLOAT, ECSValueType::FLOAT, p_slot);
	if (_is_fixed(p_slot)) {
		real_source[result] = p_slot;
	}
	return result;
}

int ECSBatchCompiler::_to_real(int p_slot) {
	if (const int *source = real_source.getptr(p_slot)) {
		return *source;
	}
	// Adding two 32-bit values in 64 bits and rounding once gives the same
	// result as adding them in 32 bits.
	if (const RealOp *op = real_ops.getptr(p_slot)) {
		return _emit(op->op, ECSValueType::REAL, op->a, op->b);
	}
	return _emit(ECSOp::FLOAT_TO_REAL, ECSValueType::REAL, p_slot);
}

/* Values */

ECSBatchCompiler::Value ECSBatchCompiler::_constant_value(const Variant &p_value, const P::Node *p_node) {
	Value result;
	result.kind = Value::DATA;
	result.type = p_value.get_type();
	switch (result.type) {
		case Variant::BOOL:
			result.slots[0] = _constant(0, (bool)p_value, ECSValueType::BOOL);
			break;
		case Variant::INT:
			result.slots[0] = _constant(0, p_value, ECSValueType::INT);
			break;
		case Variant::FLOAT:
			result.slots[0] = _constant(p_value, 0, ECSValueType::FLOAT);
			break;
		case Variant::VECTOR2: {
			const Vector2 v = p_value;
			result.slots[0] = _constant(v.x, 0, ECSValueType::REAL);
			result.slots[1] = _constant(v.y, 0, ECSValueType::REAL);
		} break;
		case Variant::VECTOR3: {
			const Vector3 v = p_value;
			result.slots[0] = _constant(v.x, 0, ECSValueType::REAL);
			result.slots[1] = _constant(v.y, 0, ECSValueType::REAL);
			result.slots[2] = _constant(v.z, 0, ECSValueType::REAL);
		} break;
		default:
			_fail(p_node, vformat("a constant of type '%s' is not supported yet.", Variant::get_type_name(result.type)));
			return Value();
	}
	return result;
}

ECSBatchCompiler::Value ECSBatchCompiler::_convert(const Value &p_value, Variant::Type p_type, const P::Node *p_node) {
	if (_failed()) {
		return Value();
	}
	if (p_value.kind != Value::DATA) {
		_fail(p_node, "a plain value is needed here.");
		return Value();
	}
	if (p_value.type == p_type) {
		return p_value;
	}
	Value result = p_value;
	result.type = p_type;
	result.location = false;
	if (p_value.type == Variant::INT && p_type == Variant::FLOAT) {
		result.slots[0] = _emit(ECSOp::INT_TO_FLOAT, ECSValueType::FLOAT, p_value.slots[0]);
	} else if (p_value.type == Variant::FLOAT && p_type == Variant::INT) {
		result.slots[0] = _emit(ECSOp::FLOAT_TO_INT, ECSValueType::INT, p_value.slots[0]);
	} else {
		_fail(p_node, vformat("converting '%s' to '%s' is not supported yet.", Variant::get_type_name(p_value.type), Variant::get_type_name(p_type)));
		return Value();
	}
	return result;
}

// For a variable, which must not change together with the value it came from.
ECSBatchCompiler::Value ECSBatchCompiler::_copy(const Value &p_value) {
	Value result = p_value;
	if (p_value.kind == Value::DATA) {
		for (int i = 0; i < ECSProgram::get_component_count(p_value.type); i++) {
			result.slots[i] = _new_slot(program->slots[p_value.slots[i]].type);
			_emit_move(result.slots[i], p_value.slots[i], -1);
		}
	}
	return result;
}

// Keeps a value that was already decided, such as a condition, even if the code
// that follows changes the variable it came from.
ECSBatchCompiler::Value ECSBatchCompiler::_settle(const Value &p_value) {
	bool fixed = true;
	for (int i = 0; i < ECSProgram::get_component_count(p_value.type); i++) {
		fixed = fixed && _is_fixed(p_value.slots[i]);
	}
	Value result = fixed ? p_value : _copy(p_value);
	result.location = false;
	return result;
}

static String _shared_key(const Object *p_object, const StringName &p_name) {
	return itos(p_object->get_instance_id()) + ":" + String(p_name);
}

void ECSBatchCompiler::_mark_written(Object *p_object, const StringName &p_name) {
	const String key = _shared_key(p_object, p_name);
	if (!written.has(key)) {
		written.insert(key);
		found_written = true;
	}
}

int ECSBatchCompiler::add_variable(ECSBatchCode &r_code, const StringName &p_name, int p_member, Variant::Type p_type, int p_rows) {
	ECSBatchVariable variable;
	variable.name = p_name;
	variable.member = p_member;
	variable.type = p_type;
	for (int i = 0; i < ECSProgram::get_component_count(p_type); i++) {
		ECSColumn column;
		column.type = ECSProgram::get_value_type(p_type);
		column.data.resize((size_t)p_rows * ECSProgram::get_value_size(column.type));
		r_code.columns.push_back(column);
		variable.columns[i] = r_code.columns.size() - 1;
	}
	r_code.variables.push_back(variable);
	return r_code.variables.size() - 1;
}

int ECSBatchCompiler::_column_slot(int p_column) {
	if (const int *found = column_slots.getptr(p_column)) {
		return *found;
	}
	const int slot = _new_slot(batch->columns[p_column].type);
	program->slots[slot].kind = ECSSlot::COLUMN;
	program->slots[slot].column = p_column;
	program->slots[slot].single_write = false;
	column_slots[p_column] = slot;
	return slot;
}

int ECSBatchCompiler::_get_cell(Object *p_object, const StringName &p_name, int p_member, Variant::Type p_type, int p_component, bool p_is_object) {
	int shared = -1;
	for (uint32_t i = 0; i < program->shared_cells.size(); i++) {
		if (program->shared_cells[i].object == p_object->get_instance_id() && program->shared_cells[i].member == p_member) {
			shared = i;
		}
	}
	if (shared < 0) {
		ECSSharedValue value;
		value.object = p_object->get_instance_id();
		value.name = p_name;
		value.member = p_member;
		value.type = p_type;
		value.is_object = p_is_object;
		program->shared_cells.push_back(value);
		shared = program->shared_cells.size() - 1;
	}
	for (uint32_t i = 0; i < program->cells.size(); i++) {
		if (program->cells[i].shared == shared && program->cells[i].component == p_component) {
			return i;
		}
	}
	ECSCell cell;
	cell.shared = shared;
	cell.component = p_component;
	cell.type = p_is_object ? ECSValueType::INT : ECSProgram::get_value_type(p_type);
	cell.is_object = p_is_object;
	program->cells.push_back(cell);
	return program->cells.size() - 1;
}

ECSBatchCompiler::Value ECSBatchCompiler::_member(const Value &p_base, const StringName &p_name, const P::Node *p_node) {
	Object *object = p_base.kind == Value::SELF ? (*objects)[0] : p_base.object;
	if (p_base.kind == Value::SHARED && !p_base.object->get_script_instance()) {
		_use_script(p_base.object);
		return _engine_property(p_base, p_name, p_node);
	}
	Script *script = _get_script(object, p_node);
	if (!script) {
		return Value();
	}
	if (!script->tree->has_member(p_name) || script->tree->get_member(p_name).type != P::ClassNode::Member::VARIABLE) {
		return _engine_property(p_base, p_name, p_node);
	}
	const P::VariableNode *variable = script->tree->get_member(p_name).variable;
	if (variable->is_static || variable->property != P::VariableNode::PROP_NONE) {
		_fail(p_node, vformat("'%s' is static or has a setter or getter.", p_name));
		return Value();
	}
	const P::DataType &type = variable->type_constraint;
	const int member = ECSProgram::find_member(object, p_name);
	if (member < 0 || !type.is_hard_type() || type.is_variant()) {
		_fail(p_node, vformat("'%s' has no fixed type.", p_name));
		return Value();
	}

	if (type.kind != P::DataType::BUILTIN && type.kind != P::DataType::ENUM) {
		// A reference to another object.
		Object *first = ECSProgram::get_member(object, member)->get_validated_object();
		if (!first) {
			_fail(p_node, vformat("'%s' is null.", p_name));
			return Value();
		}
		// What is below an object moves with it.
		for (Node *node = Object::cast_to<Node>(first); node; node = node->get_parent()) {
			if (members.has(node)) {
				_fail(p_node, vformat("'%s' is one of the objects in the batch or below one, which is not supported yet.", p_name));
				return Value();
			}
		}
		if (p_base.kind == Value::SELF) {
			for (Object *other : *objects) {
				if (ECSProgram::get_member(other, member)->get_validated_object() != first) {
					_fail(p_node, vformat("'%s' is a different object for each one in the batch, which is not supported yet.", p_name));
					return Value();
				}
			}
			if (!batch->self_references.has(member)) {
				batch->self_references.push_back(member);
			}
		} else {
			if (written.has(_shared_key(object, p_name))) {
				_fail(p_node, vformat("'%s' is read and changed by the same script.", p_name));
				return Value();
			}
		}
		if (p_base.kind != Value::SELF) {
			// Those of the objects themselves are in `self_references`.
			ECSReference reference;
			reference.holder = object->get_instance_id();
			reference.name = p_name;
			reference.member = member;
			reference.value = first->get_instance_id();
			batch->references.push_back(reference);
		}
		Value result;
		result.kind = Value::SHARED;
		result.object = first;
		return result;
	}

	const Variant::Type builtin = type.kind == P::DataType::ENUM ? Variant::INT : type.builtin_type;
	Value result;
	result.type = builtin;
	const int count = ECSProgram::get_component_count(builtin);
	if (count == 0) {
		const bool array = builtin == Variant::PACKED_INT32_ARRAY || builtin == Variant::PACKED_FLOAT32_ARRAY || builtin == Variant::PACKED_VECTOR2_ARRAY || builtin == Variant::PACKED_VECTOR3_ARRAY;
		if (!array || p_base.kind != Value::SHARED) {
			_fail(p_node, vformat("the type of '%s' is not supported here yet.", p_name));
			return Value();
		}
		result.kind = Value::ARRAY;
		for (uint32_t i = 0; i < program->arrays.size(); i++) {
			if (program->arrays[i].object == object->get_instance_id() && program->arrays[i].member == member) {
				result.array = i;
				return result;
			}
		}
		ECSArray shared;
		shared.object = object->get_instance_id();
		shared.name = p_name;
		shared.member = member;
		shared.type = builtin;
		program->arrays.push_back(shared);
		result.array = program->arrays.size() - 1;
		return result;
	}

	result.kind = Value::DATA;
	if (p_base.kind == Value::SELF) {
		int index = batch->find_variable(p_name);
		if (index < 0) {
			index = add_variable(*batch, p_name, member, builtin, objects->size());
		}
		for (int i = 0; i < count; i++) {
			result.slots[i] = _column_slot(batch->variables[index].columns[i]);
		}
		result.location = true;
		return result;
	}
	if (written.has(_shared_key(object, p_name))) {
		// An object of the batch may read what another one wrote.
		result.location = true;
		for (int i = 0; i < count; i++) {
			ECSInstruction load;
			load.op = ECSOp::LOAD_CELL;
			load.target = _get_cell(object, p_name, member, builtin, i, false);
			load.dst = _new_slot(ECSProgram::get_value_type(builtin));
			_emit_effect(load, p_node);
			result.slots[i] = load.dst;
		}
		return result;
	}
	ECSUniform uniform;
	uniform.object = object->get_instance_id();
	uniform.name = p_name;
	uniform.member = member;
	uniform.type = builtin;
	for (int i = 0; i < count; i++) {
		uniform.slots[i] = _new_slot(ECSProgram::get_value_type(builtin));
		program->slots[uniform.slots[i]].kind = ECSSlot::UNIFORM;
		result.slots[i] = uniform.slots[i];
	}
	program->uniforms.push_back(uniform);
	return result;
}

ECSBatchCompiler::Value ECSBatchCompiler::_engine_property(const Value &p_base, const StringName &p_name, const P::Node *p_node) {
	Value result;
	result.kind = Value::DATA;
	if (p_base.kind == Value::SELF) {
		if (!Object::cast_to<Node3D>((*objects)[0]) || (p_name != SNAME("position") && p_name != SNAME("rotation"))) {
			_fail(p_node, vformat("'%s' is not available in a batch yet.", p_name));
			return Value();
		}
		result.type = Variant::VECTOR3;
		result.location = true;
		int index = batch->find_variable(p_name);
		if (index < 0) {
			index = add_variable(*batch, p_name, -1, Variant::VECTOR3, objects->size());
		}
		for (int i = 0; i < 3; i++) {
			result.slots[i] = _column_slot(batch->variables[index].columns[i]);
		}
		return result;
	}

	Variant value;
	if (!ECSProgram::get_engine_property(p_base.object, p_name, value)) {
		_fail(p_node, vformat("'%s' is not a variable, or an engine property that a batch can read without running other code.", p_name));
		return Value();
	}
	result.type = value.get_type();
	const int count = ECSProgram::get_component_count(result.type);
	if (count == 0) {
		_fail(p_node, vformat("the type of '%s' is not supported yet.", p_name));
		return Value();
	}
	ECSUniform uniform;
	uniform.object = p_base.object->get_instance_id();
	uniform.name = p_name;
	uniform.type = result.type;
	for (int i = 0; i < count; i++) {
		uniform.slots[i] = _new_slot(ECSProgram::get_value_type(result.type));
		program->slots[uniform.slots[i]].kind = ECSSlot::UNIFORM;
		result.slots[i] = uniform.slots[i];
	}
	program->uniforms.push_back(uniform);
	return result;
}

/* Expressions */

static int _component_index(const StringName &p_name, Variant::Type p_type) {
	const int count = p_type == Variant::VECTOR2 ? 2 : (p_type == Variant::VECTOR3 ? 3 : 0);
	const char *names[3] = { "x", "y", "z" };
	for (int i = 0; i < count; i++) {
		if (p_name == names[i]) {
			return i;
		}
	}
	return -1;
}

// The declaration of a local variable, a parameter or the variable of a loop.
static const P::Node *_get_local(const P::Node *p_node) {
	if (p_node->type != P::Node::IDENTIFIER) {
		return nullptr;
	}
	const P::IdentifierNode *identifier = static_cast<const P::IdentifierNode *>(p_node);
	switch (identifier->source) {
		case P::IdentifierNode::FUNCTION_PARAMETER:
			return identifier->parameter_source;
		case P::IdentifierNode::LOCAL_VARIABLE:
			return identifier->variable_source;
		case P::IdentifierNode::LOCAL_ITERATOR:
			return identifier->bind_source;
		default:
			return nullptr;
	}
}

ECSBatchCompiler::Value ECSBatchCompiler::_expression(const P::ExpressionNode *p_node, int p_mask) {
	if (_failed()) {
		return Value();
	}
	if (p_node->is_constant) {
		return _constant_value(p_node->reduced_value, p_node);
	}
	switch (p_node->type) {
		case P::Node::SELF:
			return frame->self;

		case P::Node::IDENTIFIER: {
			const P::IdentifierNode *identifier = static_cast<const P::IdentifierNode *>(p_node);
			if (identifier->source == P::IdentifierNode::MEMBER_VARIABLE || identifier->source == P::IdentifierNode::INHERITED_VARIABLE) {
				return _member(frame->self, identifier->name, p_node);
			}
			const P::Node *source = _get_local(identifier);
			if (const Value *found = source ? frame->variables.getptr(source) : nullptr) {
				return *found;
			}
			_fail(p_node, vformat("'%s' cannot be used in a batch yet.", identifier->name));
			return Value();
		}

		case P::Node::SUBSCRIPT: {
			const P::SubscriptNode *subscript = static_cast<const P::SubscriptNode *>(p_node);
			const Value base = _expression(subscript->base, p_mask);
			if (_failed()) {
				return Value();
			}
			if (subscript->is_attribute) {
				const StringName &name = subscript->attribute->name;
				if (base.kind == Value::SELF || base.kind == Value::SHARED) {
					return _member(base, name, p_node);
				}
				const int component = base.kind == Value::DATA ? _component_index(name, base.type) : -1;
				if (component < 0) {
					_fail(p_node, vformat("'%s' is not supported here yet.", name));
					return Value();
				}
				Value result;
				result.kind = Value::DATA;
				result.type = Variant::FLOAT;
				result.slots[0] = _to_float(base.slots[component]);
				return result;
			}
			if (base.kind != Value::ARRAY) {
				_fail(p_node, "indexing is only supported for packed arrays.");
				return Value();
			}
			Place place;
			place.kind = Place::ELEMENT;
			place.array = base.array;
			place.index = _convert(_expression(subscript->index, p_mask), Variant::INT, subscript->index).slots[0];
			return _read_place(place, p_mask, p_node);
		}

		case P::Node::UNARY_OPERATOR: {
			const P::UnaryOpNode *unary = static_cast<const P::UnaryOpNode *>(p_node);
			Value value = _expression(unary->operand, p_mask);
			if (_failed()) {
				return Value();
			}
			if (value.kind != Value::DATA) {
				_fail(p_node, "a plain value is needed here.");
				return Value();
			}
			if (unary->operation == P::UnaryOpNode::OP_POSITIVE) {
				return value;
			}
			value.location = false;
			if (unary->operation == P::UnaryOpNode::OP_LOGIC_NOT && value.type == Variant::BOOL) {
				value.slots[0] = _emit(ECSOp::NOT, ECSValueType::BOOL, value.slots[0]);
				return value;
			}
			if (unary->operation == P::UnaryOpNode::OP_NEGATIVE && value.type != Variant::BOOL) {
				const ECSValueType type = ECSProgram::get_value_type(value.type);
				const ECSOp op = type == ECSValueType::INT ? ECSOp::NEG_INT : (type == ECSValueType::FLOAT ? ECSOp::NEG_FLOAT : ECSOp::NEG_REAL);
				for (int i = 0; i < ECSProgram::get_component_count(value.type); i++) {
					value.slots[i] = _emit(op, type, value.slots[i]);
				}
				return value;
			}
			_fail(p_node, "this operator is not supported yet.");
			return Value();
		}

		case P::Node::BINARY_OPERATOR: {
			const P::BinaryOpNode *binary = static_cast<const P::BinaryOpNode *>(p_node);
			const bool is_and = binary->operation == P::BinaryOpNode::OP_LOGIC_AND;
			Value left = _expression(binary->left_operand, p_mask);
			if (_failed()) {
				return Value();
			}
			if (is_and || binary->operation == P::BinaryOpNode::OP_LOGIC_OR) {
				if (left.type != Variant::BOOL) {
					_fail(p_node, "only bool values are supported here yet.");
					return Value();
				}
				// The right side only runs where the left side does not decide.
				left = _settle(left);
				const int mask = is_and ? _and_mask(p_mask, left.slots[0]) : _and_not_mask(p_mask, left.slots[0]);
				const Value right = _expression(binary->right_operand, mask);
				if (_failed()) {
					return Value();
				}
				if (right.type != Variant::BOOL) {
					_fail(p_node, "only bool values are supported here yet.");
					return Value();
				}
				Value result = left;
				result.location = false;
				result.slots[0] = _emit(is_and ? ECSOp::AND : ECSOp::OR, ECSValueType::BOOL, left.slots[0], right.slots[0]);
				return result;
			}
			const int before = effects;
			const Value right = _expression(binary->right_operand, p_mask);
			if (effects != before && left.location) {
				_fail(p_node, "the right side changes something while the left side still needs it.");
				return Value();
			}
			return _binary(binary->variant_op, left, right, p_node);
		}

		case P::Node::TERNARY_OPERATOR: {
			const P::TernaryOpNode *ternary = static_cast<const P::TernaryOpNode *>(p_node);
			Value condition = _expression(ternary->condition, p_mask);
			if (_failed()) {
				return Value();
			}
			if (condition.type != Variant::BOOL) {
				_fail(p_node, "only a bool condition is supported yet.");
				return Value();
			}
			condition = _settle(condition);
			const Value if_true = _expression(ternary->true_expr, _and_mask(p_mask, condition.slots[0]));
			const Value if_false = _expression(ternary->false_expr, _and_not_mask(p_mask, condition.slots[0]));
			if (_failed()) {
				return Value();
			}
			if (if_true.kind != Value::DATA || if_false.kind != Value::DATA || if_true.type != if_false.type) {
				_fail(p_node, "both results must be plain values of the same type.");
				return Value();
			}
			Value result = if_true;
			result.location = false;
			for (int i = 0; i < ECSProgram::get_component_count(result.type); i++) {
				result.slots[i] = _emit(ECSOp::SELECT, ECSProgram::get_value_type(result.type), if_true.slots[i], if_false.slots[i], condition.slots[0]);
			}
			return result;
		}

		case P::Node::CALL:
			return _call(static_cast<const P::CallNode *>(p_node), p_mask);

		default:
			_fail(p_node, "this kind of expression is not supported yet.");
			return Value();
	}
}

ECSBatchCompiler::Value ECSBatchCompiler::_binary(Variant::Operator p_operator, Value p_left, Value p_right, const P::Node *p_node) {
	if (_failed()) {
		return Value();
	}
	if (p_left.kind != Value::DATA || p_right.kind != Value::DATA) {
		_fail(p_node, "operators are only supported on plain values yet.");
		return Value();
	}
	const int left_count = ECSProgram::get_component_count(p_left.type);
	const int right_count = ECSProgram::get_component_count(p_right.type);
	Value result;
	result.kind = Value::DATA;

	const bool compare = p_operator <= Variant::OP_GREATER_EQUAL;
	const bool arithmetic = p_operator == Variant::OP_ADD || p_operator == Variant::OP_SUBTRACT || p_operator == Variant::OP_MULTIPLY || p_operator == Variant::OP_DIVIDE;
	if (left_count > 1 || right_count > 1) {
		// At least one vector.
		const bool same = p_left.type == p_right.type;
		const bool scaled = !same && p_left.type != Variant::BOOL && p_right.type != Variant::BOOL &&
				((p_operator == Variant::OP_MULTIPLY && (left_count == 1 || right_count == 1)) || (p_operator == Variant::OP_DIVIDE && right_count == 1));
		if (same && (p_operator == Variant::OP_EQUAL || p_operator == Variant::OP_NOT_EQUAL)) {
			const bool equal = p_operator == Variant::OP_EQUAL;
			result.type = Variant::BOOL;
			for (int i = 0; i < left_count; i++) {
				const int part = _emit(equal ? ECSOp::EQ_REAL : ECSOp::NE_REAL, ECSValueType::BOOL, p_left.slots[i], p_right.slots[i]);
				result.slots[0] = i == 0 ? part : _emit(equal ? ECSOp::AND : ECSOp::OR, ECSValueType::BOOL, result.slots[0], part);
			}
			return result;
		}
		if (!(same && arithmetic) && !scaled) {
			_fail(p_node, "this operator is not supported for these types yet.");
			return Value();
		}
		for (Value *value : { &p_left, &p_right }) {
			if (ECSProgram::get_component_count(value->type) == 1) {
				const int real = value->type == Variant::INT ? _emit(ECSOp::INT_TO_REAL, ECSValueType::REAL, value->slots[0]) : _to_real(value->slots[0]);
				for (int &slot : value->slots) {
					slot = real;
				}
			}
		}
		const int count = MAX(left_count, right_count);
		result.type = left_count > 1 ? p_left.type : p_right.type;
		const ECSOp op = p_operator == Variant::OP_ADD ? ECSOp::ADD_REAL : (p_operator == Variant::OP_SUBTRACT ? ECSOp::SUB_REAL : (p_operator == Variant::OP_MULTIPLY ? ECSOp::MUL_REAL : ECSOp::DIV_REAL));
		for (int i = 0; i < count; i++) {
			result.slots[i] = _emit(op, ECSValueType::REAL, p_left.slots[i], p_right.slots[i]);
		}
		return result;
	}

	if (p_left.type == Variant::BOOL || p_right.type == Variant::BOOL) {
		_fail(p_node, "this operator is not supported for bool yet.");
		return Value();
	}
	const bool integer = p_left.type == Variant::INT && p_right.type == Variant::INT;
	if (!compare && !arithmetic) {
		_fail(p_node, "this operator is not supported yet.");
		return Value();
	}
	if (integer && p_operator == Variant::OP_DIVIDE) {
		_fail(p_node, "dividing whole numbers is not supported yet.");
		return Value();
	}
	const Variant::Type type = integer ? Variant::INT : Variant::FLOAT;
	p_left = _convert(p_left, type, p_node);
	p_right = _convert(p_right, type, p_node);
	int a = p_left.slots[0];
	int b = p_right.slots[0];
	if (compare) {
		result.type = Variant::BOOL;
		if (p_operator == Variant::OP_GREATER || p_operator == Variant::OP_GREATER_EQUAL) {
			SWAP(a, b);
		}
		ECSOp op = ECSOp::EQ_FLOAT;
		switch (p_operator) {
			case Variant::OP_EQUAL:
				op = integer ? ECSOp::EQ_INT : ECSOp::EQ_FLOAT;
				break;
			case Variant::OP_NOT_EQUAL:
				op = integer ? ECSOp::NE_INT : ECSOp::NE_FLOAT;
				break;
			case Variant::OP_LESS:
			case Variant::OP_GREATER:
				op = integer ? ECSOp::LT_INT : ECSOp::LT_FLOAT;
				break;
			default:
				op = integer ? ECSOp::LE_INT : ECSOp::LE_FLOAT;
				break;
		}
		result.slots[0] = _emit(op, ECSValueType::BOOL, a, b);
		return result;
	}
	result.type = type;
	const int step = p_operator == Variant::OP_ADD ? 0 : (p_operator == Variant::OP_SUBTRACT ? 1 : (p_operator == Variant::OP_MULTIPLY ? 2 : 3));
	const ECSOp float_ops[4] = { ECSOp::ADD_FLOAT, ECSOp::SUB_FLOAT, ECSOp::MUL_FLOAT, ECSOp::DIV_FLOAT };
	const ECSOp int_ops[3] = { ECSOp::ADD_INT, ECSOp::SUB_INT, ECSOp::MUL_INT };
	result.slots[0] = _emit(integer ? int_ops[step] : float_ops[step], integer ? ECSValueType::INT : ECSValueType::FLOAT, a, b);
	if (!integer && step < 2 && real_source.has(a) && real_source.has(b)) {
		real_ops[result.slots[0]] = { step == 0 ? ECSOp::ADD_REAL : ECSOp::SUB_REAL, real_source[a], real_source[b] };
	}
	return result;
}

/* Calls */

ECSBatchCompiler::Value ECSBatchCompiler::_call_utility(const StringName &p_name, LocalVector<Value> &p_arguments, const P::Node *p_node, bool &r_found) {
	struct Utility {
		const char *name;
		ECSOp op;
		Variant::Type type;
		uint32_t arguments;
	};
	static const Utility utilities[] = {
		{ "atan2", ECSOp::ATAN2_FLOAT, Variant::FLOAT, 2 },
		{ "sqrt", ECSOp::SQRT_FLOAT, Variant::FLOAT, 1 },
		{ "sin", ECSOp::SIN_FLOAT, Variant::FLOAT, 1 },
		{ "cos", ECSOp::COS_FLOAT, Variant::FLOAT, 1 },
		{ "absf", ECSOp::ABS_FLOAT, Variant::FLOAT, 1 },
		{ "minf", ECSOp::MIN_FLOAT, Variant::FLOAT, 2 },
		{ "maxf", ECSOp::MAX_FLOAT, Variant::FLOAT, 2 },
		{ "clampf", ECSOp::CLAMP_FLOAT, Variant::FLOAT, 3 },
		{ "mini", ECSOp::MIN_INT, Variant::INT, 2 },
		{ "maxi", ECSOp::MAX_INT, Variant::INT, 2 },
		{ "clampi", ECSOp::CLAMP_INT, Variant::INT, 3 },
	};
	for (const Utility &utility : utilities) {
		if (p_name != utility.name || p_arguments.size() != utility.arguments) {
			continue;
		}
		r_found = true;
		int slots[3] = { -1, -1, -1 };
		for (uint32_t i = 0; i < p_arguments.size(); i++) {
			slots[i] = _convert(p_arguments[i], utility.type, p_node).slots[0];
		}
		if (_failed()) {
			return Value();
		}
		Value result;
		result.kind = Value::DATA;
		result.type = utility.type;
		result.slots[0] = _emit(utility.op, ECSProgram::get_value_type(utility.type), slots[0], slots[1], slots[2]);
		return result;
	}
	return Value();
}

ECSBatchCompiler::Value ECSBatchCompiler::_construct(Variant::Type p_type, LocalVector<Value> &p_arguments, const P::Node *p_node) {
	if (p_arguments.size() == 1 && (p_type == Variant::INT || p_type == Variant::FLOAT || p_arguments[0].type == p_type)) {
		return _convert(p_arguments[0], p_type, p_node);
	}
	const int count = ECSProgram::get_component_count(p_type);
	if (count > 1 && (int)p_arguments.size() == count) {
		Value result;
		result.kind = Value::DATA;
		result.type = p_type;
		for (int i = 0; i < count; i++) {
			const Value part = _convert(p_arguments[i], Variant::FLOAT, p_node);
			if (_failed()) {
				return Value();
			}
			result.slots[i] = _to_real(part.slots[0]);
		}
		return result;
	}
	_fail(p_node, vformat("creating a '%s' this way is not supported yet.", Variant::get_type_name(p_type)));
	return Value();
}

ECSBatchCompiler::Value ECSBatchCompiler::_call_vector_method(const Value &p_base, const StringName &p_name, LocalVector<Value> &p_arguments, const P::Node *p_node) {
	const int count = ECSProgram::get_component_count(p_base.type);
	const bool length = p_name == SNAME("length") || p_name == SNAME("length_squared");
	const bool distance = p_name == SNAME("distance_to") || p_name == SNAME("distance_squared_to");
	const bool dot = p_name == SNAME("dot");
	if (count < 2 || (!length && !distance && !dot) || p_arguments.size() != (length ? 0 : 1) || (!length && p_arguments[0].type != p_base.type)) {
		_fail(p_node, vformat("'%s()' is not supported here yet.", p_name));
		return Value();
	}
	int sum = -1;
	for (int i = 0; i < count; i++) {
		int a = p_base.slots[i];
		int b = a;
		if (dot) {
			b = p_arguments[0].slots[i];
		} else if (distance) {
			// Vector2 and Vector3 subtract in opposite order. The square is the same.
			a = b = _emit(ECSOp::SUB_REAL, ECSValueType::REAL, p_arguments[0].slots[i], a);
		}
		const int product = _emit(ECSOp::MUL_REAL, ECSValueType::REAL, a, b);
		sum = i == 0 ? product : _emit(ECSOp::ADD_REAL, ECSValueType::REAL, sum, product);
	}
	if (p_name == SNAME("length") || p_name == SNAME("distance_to")) {
		sum = _emit(ECSOp::SQRT_REAL, ECSValueType::REAL, sum);
	}
	Value result;
	result.kind = Value::DATA;
	result.type = Variant::FLOAT;
	result.slots[0] = _to_float(sum);
	return result;
}

ECSBatchCompiler::Value ECSBatchCompiler::_call(const P::CallNode *p_node, int p_mask) {
	if (p_node->is_super || !p_node->callee) {
		_fail(p_node, "this kind of call is not supported yet.");
		return Value();
	}
	Value base = frame->self;
	bool by_name = p_node->callee->type == P::Node::IDENTIFIER;
	if (!by_name) {
		if (p_node->callee->type != P::Node::SUBSCRIPT || !static_cast<const P::SubscriptNode *>(p_node->callee)->is_attribute) {
			_fail(p_node, "this kind of call is not supported yet.");
			return Value();
		}
		base = _expression(static_cast<const P::SubscriptNode *>(p_node->callee)->base, p_mask);
	}
	LocalVector<Value> arguments;
	bool reads_location = base.location;
	for (const P::ExpressionNode *argument : p_node->arguments) {
		const int before = effects;
		arguments.push_back(_expression(argument, p_mask));
		if (effects != before && reads_location) {
			_fail(p_node, "an argument changes something while an earlier one still needs it.");
		}
		reads_location = reads_location || arguments[arguments.size() - 1].location;
	}
	if (_failed()) {
		return Value();
	}
	const StringName &name = p_node->function_name;

	if (by_name) {
		const Variant::Type type = P::get_builtin_type(name);
		if (type < Variant::VARIANT_MAX) {
			return _construct(type, arguments, p_node);
		}
	}
	if (base.kind == Value::DATA) {
		return _call_vector_method(base, name, arguments, p_node);
	}
	if (base.kind == Value::ARRAY && name == SNAME("size")) {
		// Nothing in a batch can change the size of an array.
		ECSInstruction load;
		load.op = ECSOp::LOAD_SIZE;
		load.target = base.array;
		load.dst = _new_slot(ECSValueType::INT);
		_emit_effect(load, p_node);
		Value result;
		result.kind = Value::DATA;
		result.type = Variant::INT;
		result.slots[0] = load.dst;
		return result;
	}
	if (base.kind != Value::SELF && base.kind != Value::SHARED) {
		_fail(p_node, vformat("'%s()' is not supported here yet.", name));
		return Value();
	}

	Script *script = _get_script(base.kind == Value::SELF ? (*objects)[0] : base.object, p_node);
	if (!script) {
		return Value();
	}
	if (!script->tree->has_function(name)) {
		bool found = false;
		if (by_name) {
			const Value result = _call_utility(name, arguments, p_node, found);
			if (found) {
				return result;
			}
		}
		if (base.kind == Value::SELF && name == SNAME("queue_free") && arguments.is_empty()) {
			// Nothing happens before the end of the frame, so the batch only takes a note.
			if (batch->free_column < 0) {
				ECSColumn column;
				column.type = ECSValueType::BOOL;
				column.data.resize(objects->size());
				batch->free_column = batch->columns.size();
				batch->columns.push_back(column);
			}
			_emit_move(_column_slot(batch->free_column), _constant(0, 1, ECSValueType::BOOL), p_mask);
			effects++;
			return Value();
		}
		_fail(p_node, vformat("the engine function '%s()' is not available in a batch yet.", name));
		return Value();
	}
	return _call_function(base, script, script->tree->get_member(name).function, arguments, p_mask, p_node);
}

static const P::SuiteNode *_get_loop_body(const P::Node *p_statement) {
	switch (p_statement->type) {
		case P::Node::FOR:
			return static_cast<const P::ForNode *>(p_statement)->loop;
		case P::Node::WHILE:
			return static_cast<const P::WhileNode *>(p_statement)->loop;
		default:
			return nullptr;
	}
}

// SuiteNode::has_return only tells whether every path returns.
static bool _contains_return(const P::SuiteNode *p_suite) {
	if (!p_suite) {
		return false;
	}
	for (const P::Node *statement : p_suite->statements) {
		if (statement->type == P::Node::RETURN) {
			return true;
		}
		if (statement->type == P::Node::IF) {
			const P::IfNode *branch = static_cast<const P::IfNode *>(statement);
			if (_contains_return(branch->true_block) || _contains_return(branch->false_block)) {
				return true;
			}
		}
		if (const P::SuiteNode *body = _get_loop_body(statement)) {
			if (_contains_return(body)) {
				return true;
			}
		}
	}
	return false;
}

static bool _may_return(const P::Node *p_statement) {
	if (p_statement->type == P::Node::IF) {
		const P::IfNode *branch = static_cast<const P::IfNode *>(p_statement);
		return _contains_return(branch->true_block) || _contains_return(branch->false_block);
	}
	return _contains_return(_get_loop_body(p_statement));
}

// Not those that belong to a loop inside.
static bool _contains_break_or_continue(const P::SuiteNode *p_suite) {
	if (!p_suite) {
		return false;
	}
	for (const P::Node *statement : p_suite->statements) {
		if (statement->type == P::Node::BREAK || statement->type == P::Node::CONTINUE) {
			return true;
		}
		if (statement->type == P::Node::IF) {
			const P::IfNode *branch = static_cast<const P::IfNode *>(statement);
			if (_contains_break_or_continue(branch->true_block) || _contains_break_or_continue(branch->false_block)) {
				return true;
			}
		}
	}
	return false;
}

ECSBatchCompiler::Value ECSBatchCompiler::_call_function(const Value &p_self, Script *p_script, const P::FunctionNode *p_function, const LocalVector<Value> &p_arguments, int p_mask, const P::Node *p_node) {
	if (depth > 16) {
		_fail(p_node, "functions that call themselves are not supported.");
		return Value();
	}
	if (p_function->is_coroutine || p_function->is_vararg() || !p_function->body || p_function->parameters.size() != p_arguments.size()) {
		_fail(p_node, vformat("'%s()' cannot be used in a batch yet.", p_function->identifier->name));
		return Value();
	}
	Frame inner;
	inner.self = p_self;
	inner.script = p_script;
	const P::DataType &return_type = p_function->return_type_constraint;
	if (return_type.kind == P::DataType::BUILTIN) {
		inner.return_type = return_type.builtin_type;
	} else {
		_fail(p_node, vformat("the result type of '%s()' is not supported yet.", p_function->identifier->name));
		return Value();
	}
	_find_assigned(p_function->body, inner.assigned);

	for (uint32_t i = 0; i < p_arguments.size(); i++) {
		const P::ParameterNode *parameter = p_function->parameters[i];
		const P::DataType &type = parameter->type_constraint;
		Value value = p_arguments[i];
		if (!type.is_hard_type() || type.is_variant()) {
			_fail(p_node, vformat("'%s' has no fixed type.", parameter->identifier->name));
			return Value();
		}
		if (value.kind == Value::DATA) {
			value = _convert(value, type.kind == P::DataType::ENUM ? Variant::INT : type.builtin_type, p_node);
			if (_failed()) {
				return Value();
			}
			bool fixed = !inner.assigned.has(parameter);
			for (int slot = 0; slot < ECSProgram::get_component_count(value.type); slot++) {
				fixed = fixed && _is_fixed(value.slots[slot]);
			}
			if (!fixed) {
				value = _copy(value);
				if (inner.assigned.has(parameter)) {
					for (int slot = 0; slot < ECSProgram::get_component_count(value.type); slot++) {
						program->slots[value.slots[slot]].single_write = false;
					}
				}
			}
		}
		value.location = false;
		inner.variables[parameter] = value;
	}

	Frame *outer = frame;
	frame = &inner;
	depth++;
	inner.entry_mask = p_mask;
	for (const P::Node *statement : p_function->body->statements) {
		if (statement->type != P::Node::RETURN && inner.returned < 0 && _may_return(statement)) {
			inner.returned = _new_slot(ECSValueType::BOOL);
			program->slots[inner.returned].single_write = false;
			_emit_move(inner.returned, _constant(0, 0, ECSValueType::BOOL), -1);
		}
	}
	_suite(p_function->body, p_mask);
	depth--;
	frame = outer;
	return inner.result;
}

/* Statements */

void ECSBatchCompiler::_find_assigned(const P::SuiteNode *p_suite, HashSet<const P::Node *> &r_assigned) const {
	for (const P::Node *statement : p_suite->statements) {
		if (statement->type == P::Node::IF) {
			const P::IfNode *branch = static_cast<const P::IfNode *>(statement);
			_find_assigned(branch->true_block, r_assigned);
			if (branch->false_block) {
				_find_assigned(branch->false_block, r_assigned);
			}
		} else if (const P::SuiteNode *body = _get_loop_body(statement)) {
			_find_assigned(body, r_assigned);
		} else if (statement->type == P::Node::ASSIGNMENT) {
			const P::ExpressionNode *target = static_cast<const P::AssignmentNode *>(statement)->assignee;
			while (target->type == P::Node::SUBSCRIPT) {
				target = static_cast<const P::SubscriptNode *>(target)->base;
			}
			if (const P::Node *local = _get_local(target)) {
				r_assigned.insert(local);
			}
		}
	}
}

// Tells the first turn of a `for (;;)` loop of CGD apart. Scripts cannot use this name.
static bool _is_generated_flag(const P::Node *p_node) {
	return p_node->type == P::Node::IDENTIFIER && String(static_cast<const P::IdentifierNode *>(p_node)->name).begins_with("__gdc_first_");
}

void ECSBatchCompiler::_suite(const P::SuiteNode *p_suite, int p_mask, int p_first) {
	int mask = p_mask;
	LocalVector<int> skips;
	for (int index = p_first; index < (int)p_suite->statements.size(); index++) {
		const P::Node *statement = p_suite->statements[index];
		if (_failed() || frame->returned_all) {
			break;
		}
		bool may_leave = false; // This turn of the loop, or the function.
		const uint32_t code_size = program->code.size();
		switch (statement->type) {
			case P::Node::PASS:
			case P::Node::CONSTANT:
				break;

			case P::Node::VARIABLE: {
				const P::VariableNode *variable = static_cast<const P::VariableNode *>(statement);
				const P::DataType &type = variable->type_constraint;
				if (_is_generated_flag(variable->identifier)) {
					break; // `_while` does without it.
				}
				if (!type.is_hard_type() || type.is_variant()) {
					_fail(statement, vformat("'%s' has no fixed type.", variable->identifier->name));
					break;
				}
				Value value;
				const Variant::Type builtin = type.kind == P::DataType::BUILTIN ? type.builtin_type : (type.kind == P::DataType::ENUM ? Variant::INT : Variant::OBJECT);
				if (variable->initializer) {
					value = _expression(variable->initializer, mask);
				} else if (builtin != Variant::OBJECT) {
					Variant zero;
					Callable::CallError call_error;
					Variant::construct(builtin, zero, nullptr, 0, call_error);
					value = _constant_value(zero, statement);
				}
				if (_failed()) {
					break;
				}
				if (value.kind == Value::DATA) {
					value = _convert(value, builtin, statement);
					if (_failed()) {
						break;
					}
					const int count = ECSProgram::get_component_count(value.type);
					const bool assigned = frame->assigned.has(variable);
					bool fixed = !assigned;
					for (int i = 0; i < count; i++) {
						fixed = fixed && _is_fixed(value.slots[i]);
					}
					if (!fixed) {
						value = _copy(value);
						for (int i = 0; i < count && assigned; i++) {
							program->slots[value.slots[i]].single_write = false;
						}
					}
				} else if (value.kind != Value::SELF && value.kind != Value::SHARED) {
					_fail(statement, "this variable is not supported yet.");
					break;
				} else if (frame->assigned.has(variable)) {
					_fail(statement, "changing which object a variable refers to is not supported yet.");
					break;
				}
				value.location = false;
				frame->variables[variable] = value;
			} break;

			case P::Node::ASSIGNMENT:
				_assignment(static_cast<const P::AssignmentNode *>(statement), mask);
				break;

			case P::Node::CALL:
				_call(static_cast<const P::CallNode *>(statement), mask);
				break;

			case P::Node::IF: {
				const P::IfNode *branch = static_cast<const P::IfNode *>(statement);
				may_leave = _may_return(statement) || (!frame->loops.is_empty() && (_contains_break_or_continue(branch->true_block) || _contains_break_or_continue(branch->false_block)));
				if (branch->condition->is_constant && branch->condition->reduced_value.get_type() == Variant::BOOL) {
					// CGD puts its `for (;;)` loops in an `if true`.
					const P::SuiteNode *block = branch->condition->reduced_value ? branch->true_block : branch->false_block;
					if (block) {
						_suite(block, mask);
					}
					break;
				}
				Value condition = _expression(branch->condition, mask);
				if (_failed()) {
					break;
				}
				if (condition.type != Variant::BOOL) {
					_fail(statement, "only a bool condition is supported yet.");
					break;
				}
				if (!_is_fixed(condition.slots[0])) {
					condition = _copy(condition);
				}
				const int true_mask = _and_mask(mask, condition.slots[0]);
				const int skip = _emit_skip(true_mask);
				_suite(branch->true_block, true_mask);
				_end_skip(skip);
				if (branch->false_block) {
					const int false_mask = _and_not_mask(mask, condition.slots[0]);
					const int false_skip = _emit_skip(false_mask);
					_suite(branch->false_block, false_mask);
					_end_skip(false_skip);
				}
			} break;

			case P::Node::FOR:
				_for(static_cast<const P::ForNode *>(statement), mask);
				may_leave = _may_return(statement);
				break;

			case P::Node::WHILE:
				_while(static_cast<const P::WhileNode *>(statement), mask);
				may_leave = _may_return(statement);
				break;

			case P::Node::BREAK:
			case P::Node::CONTINUE: {
				const Loop &loop = frame->loops[frame->loops.size() - 1];
				_emit_move(loop.left, _constant(0, 1, ECSValueType::BOOL), mask);
				if (statement->type == P::Node::BREAK) {
					_emit_move(loop.active, _constant(0, 0, ECSValueType::BOOL), mask);
				}
			} break;

			case P::Node::RETURN: {
				const P::ReturnNode *node = static_cast<const P::ReturnNode *>(statement);
				if (node->return_value && node->void_return) {
					// `return stop();` in a function without a result.
					if (node->return_value->type == P::Node::CALL) {
						_call(static_cast<const P::CallNode *>(node->return_value), mask);
					} else {
						_expression(node->return_value, mask);
					}
					if (_failed()) {
						break;
					}
				} else if (node->return_value) {
					const Value value = _convert(_expression(node->return_value, mask), frame->return_type, statement);
					if (_failed()) {
						break;
					}
					const int count = ECSProgram::get_component_count(value.type);
					if (mask == frame->entry_mask && frame->result.kind == Value::NONE) {
						// The only return.
						frame->result = value;
						bool fixed = true;
						for (int i = 0; i < count; i++) {
							fixed = fixed && _is_fixed(value.slots[i]);
						}
						if (!fixed) {
							frame->result = _copy(value);
						}
					} else {
						if (frame->result.kind == Value::NONE) {
							frame->result.kind = Value::DATA;
							frame->result.type = value.type;
							for (int i = 0; i < count; i++) {
								frame->result.slots[i] = _new_slot(ECSProgram::get_value_type(value.type));
								program->slots[frame->result.slots[i]].single_write = false;
							}
						}
						for (int i = 0; i < count; i++) {
							_emit_move(frame->result.slots[i], value.slots[i], mask);
						}
					}
				}
				if (mask == frame->entry_mask) {
					frame->returned_all = true;
				} else if (frame->returned >= 0) {
					_emit_move(frame->returned, _constant(0, 1, ECSValueType::BOOL), mask);
				}
				for (const Loop &loop : frame->loops) {
					_emit_move(loop.left, _constant(0, 1, ECSValueType::BOOL), mask);
					_emit_move(loop.active, _constant(0, 0, ECSValueType::BOOL), mask);
				}
			} break;

			default:
				_fail(statement, "this kind of statement is not supported yet.");
				break;
		}
		if (_failed() && mask >= 0) {
			// Not every object gets here, and often none does. So keep the batch,
			// and undo the whole step if one ever does.
			program->code.resize(code_size);
			ECSInstruction abandon;
			abandon.op = ECSOp::ABANDON;
			abandon.a = mask;
			abandon.target = program->reasons.size();
			program->reasons.push_back(error);
			error = String();
			_emit_effect(abandon, statement);
			may_leave = false;
		}
		if (statement->type == P::Node::RETURN || statement->type == P::Node::BREAK || statement->type == P::Node::CONTINUE) {
			break; // Nothing after it can run.
		}
		if (may_leave && !_failed() && !frame->returned_all) {
			// Leave out the objects that left inside this statement.
			mask = _and_not_mask(mask, frame->loops.is_empty() ? frame->returned : frame->loops[frame->loops.size() - 1].left);
			skips.push_back(_emit_skip(mask));
		}
	}
	for (int skip : skips) {
		_end_skip(skip);
	}
}

// Every turn runs for all objects that still need one. A loop looks like this:
//     active = the objects that get here
//     start: active = active && condition, skip to the end if there are none
//     the body, then repeat from the start if any object is still active
int ECSBatchCompiler::_begin_loop(const P::SuiteNode *p_body, int p_mask, int &r_start) {
	Loop loop;
	loop.active = _new_slot(ECSValueType::BOOL);
	program->slots[loop.active].single_write = false;
	_emit_move(loop.active, p_mask < 0 ? _constant(0, 1, ECSValueType::BOOL) : p_mask, -1);
	if (_contains_return(p_body) || _contains_break_or_continue(p_body)) {
		loop.left = _new_slot(ECSValueType::BOOL);
		program->slots[loop.left].single_write = false;
	}
	frame->loops.push_back(loop);
	r_start = program->code.size();
	return loop.active;
}

// Returns the skip to the end of the loop.
int ECSBatchCompiler::_begin_turn(int p_condition) {
	const Loop &loop = frame->loops[frame->loops.size() - 1];
	if (p_condition >= 0) {
		_emit_move(loop.active, _emit(ECSOp::AND, ECSValueType::BOOL, loop.active, p_condition), -1);
	}
	const int skip = _emit_skip(loop.active);
	if (loop.left >= 0) {
		_emit_move(loop.left, _constant(0, 0, ECSValueType::BOOL), -1);
	}
	return skip;
}

void ECSBatchCompiler::_end_loop(int p_start, int p_skip) {
	ECSInstruction repeat;
	repeat.op = ECSOp::REPEAT_IF_ANY;
	repeat.a = frame->loops[frame->loops.size() - 1].active;
	repeat.target = p_start;
	program->code.push_back(repeat);
	_end_skip(p_skip);
	frame->loops.resize(frame->loops.size() - 1);
}

static bool _is_only_break(const P::Node *p_statement) {
	if (p_statement->type != P::Node::IF) {
		return false;
	}
	const P::IfNode *branch = static_cast<const P::IfNode *>(p_statement);
	return !branch->false_block && branch->true_block->statements.size() == 1 && branch->true_block->statements[0]->type == P::Node::BREAK;
}

void ECSBatchCompiler::_while(const P::WhileNode *p_node, int p_mask) {
	// CGD translates `for (first; condition; update)` to this, where the name of
	// the flag cannot be used in a script:
	//     while true:
	//         if __gdc_first_0: __gdc_first_0 = false
	//         else: update
	//         if not (condition): break
	// The update can also run at the end of the turn before.
	const P::SuiteNode *update = nullptr;
	uint32_t first = 0;
	const auto &statements = p_node->loop->statements;
	const bool endless = p_node->condition->is_constant && p_node->condition->reduced_value.get_type() == Variant::BOOL && p_node->condition->reduced_value;
	if (endless && !statements.is_empty() && statements[0]->type == P::Node::IF) {
		const P::IfNode *branch = static_cast<const P::IfNode *>(statements[0]);
		if (_is_generated_flag(branch->condition)) {
			update = branch->false_block;
			first = 1;
		}
	}

	int start = 0;
	const int active = _begin_loop(p_node->loop, p_mask, start);
	int condition = -1;
	const bool generated = first > 0 && first < (uint32_t)statements.size() && _is_only_break(statements[first]);
	if (!endless || generated) {
		const P::ExpressionNode *test = generated ? static_cast<const P::IfNode *>(statements[first])->condition : p_node->condition;
		bool negate = generated;
		if (generated && !test->is_constant && test->type == P::Node::UNARY_OPERATOR && static_cast<const P::UnaryOpNode *>(test)->operation == P::UnaryOpNode::OP_LOGIC_NOT) {
			test = static_cast<const P::UnaryOpNode *>(test)->operand;
			negate = false;
		}
		const Value value = _expression(test, active);
		if (!_failed() && value.type != Variant::BOOL) {
			_fail(p_node, "only a bool condition is supported yet.");
		}
		if (_failed()) {
			frame->loops.resize(frame->loops.size() - 1);
			return;
		}
		condition = negate ? _emit(ECSOp::NOT, ECSValueType::BOOL, value.slots[0]) : value.slots[0];
		first += generated ? 1 : 0;
	}
	const int skip = _begin_turn(condition);
	// `active` changes during the turn.
	const int turn = _new_slot(ECSValueType::BOOL);
	_emit_move(turn, active, -1);
	_suite(p_node->loop, turn, first);
	if (update) {
		const int update_skip = _emit_skip(active);
		_suite(update, active);
		_end_skip(update_skip);
	}
	_end_loop(start, skip);
}

void ECSBatchCompiler::_for(const P::ForNode *p_node, int p_mask) {
	const P::DataType &type = p_node->variable->type_constraint;
	if (!type.is_hard_type() || type.is_variant() || (type.kind != P::DataType::BUILTIN && type.kind != P::DataType::ENUM)) {
		_fail(p_node, vformat("the type of '%s' is not supported in a loop yet.", p_node->variable->name));
		return;
	}

	// Counts from `from` to `to`. The limits are read once, before the first turn.
	const int zero = _constant(0, 0, ECSValueType::INT);
	int from = zero;
	int to = -1;
	int step = _constant(0, 1, ECSValueType::INT);
	int64_t direction = 1; // 0 when it is only known while running.
	Value list;
	const P::CallNode *call = p_node->list->type == P::Node::CALL ? static_cast<const P::CallNode *>(p_node->list) : nullptr;
	if (call && call->get_callee_type() == P::Node::IDENTIFIER && call->function_name == SNAME("range")) {
		int slots[3] = { -1, -1, -1 };
		const int count = call->arguments.size();
		for (int i = 0; i < count && i < 3; i++) {
			Value value = _expression(call->arguments[i], p_mask);
			if (!_failed() && (value.kind != Value::DATA || value.type != Variant::INT)) {
				_fail(p_node, "range() is only supported for whole numbers.");
			}
			if (_failed()) {
				return;
			}
			slots[i] = _settle(value).slots[0];
		}
		from = count > 1 ? slots[0] : from;
		to = count > 1 ? slots[1] : slots[0];
		if (count > 2) {
			step = slots[2];
			const P::ExpressionNode *node = call->arguments[2];
			direction = node->is_constant ? SIGN((int64_t)node->reduced_value) : 0;
			if (node->is_constant && direction == 0) {
				_fail(p_node, "range() with a step of 0 is not supported.");
				return;
			}
		}
	} else {
		list = _expression(p_node->list, p_mask);
		if (_failed()) {
			return;
		}
		if (list.kind == Value::ARRAY) {
			ECSInstruction size;
			size.op = ECSOp::LOAD_SIZE;
			size.target = list.array;
			size.dst = to = _new_slot(ECSValueType::INT);
			_emit_effect(size, p_node);
		} else if (list.kind == Value::DATA && list.type == Variant::INT) {
			to = _settle(list).slots[0];
		} else {
			_fail(p_node, "a loop over this is not supported yet.");
			return;
		}
	}

	const int counter = _new_slot(ECSValueType::INT);
	program->slots[counter].single_write = false;
	_emit_move(counter, from, -1);

	int start = 0;
	const int active = _begin_loop(p_node->loop, p_mask, start);
	int condition = -1;
	if (direction >= 0) {
		condition = _emit(ECSOp::LT_INT, ECSValueType::BOOL, counter, to);
	}
	if (direction == 0) {
		condition = _emit(ECSOp::AND, ECSValueType::BOOL, condition, _emit(ECSOp::LT_INT, ECSValueType::BOOL, zero, step));
	}
	if (direction <= 0) {
		int down = _emit(ECSOp::LT_INT, ECSValueType::BOOL, to, counter);
		if (direction == 0) {
			down = _emit(ECSOp::AND, ECSValueType::BOOL, down, _emit(ECSOp::LT_INT, ECSValueType::BOOL, step, zero));
			condition = _emit(ECSOp::OR, ECSValueType::BOOL, condition, down);
		} else {
			condition = down;
		}
	}
	const int skip = _begin_turn(condition);
	const int turn = _new_slot(ECSValueType::BOOL);
	_emit_move(turn, active, -1);

	Value value;
	value.kind = Value::DATA;
	value.type = Variant::INT;
	value.slots[0] = counter;
	if (list.kind == Value::ARRAY) {
		Place place;
		place.kind = Place::ELEMENT;
		place.array = list.array;
		place.index = counter;
		value = _read_place(place, turn, p_node);
	}
	// The script may change its variable, but not how often the loop runs.
	value = _convert(value, type.kind == P::DataType::ENUM ? Variant::INT : type.builtin_type, p_node);
	if (_failed()) {
		frame->loops.resize(frame->loops.size() - 1);
		return;
	}
	value = _copy(value);
	if (frame->assigned.has(p_node->variable)) {
		for (int i = 0; i < ECSProgram::get_component_count(value.type); i++) {
			program->slots[value.slots[i]].single_write = false;
		}
	}
	value.location = false;
	frame->variables[p_node->variable] = value;

	_suite(p_node->loop, turn);
	_emit_move(counter, _emit(ECSOp::ADD_INT, ECSValueType::INT, counter, step), -1);
	_end_loop(start, skip);
}

ECSBatchCompiler::Place ECSBatchCompiler::_place(const P::ExpressionNode *p_node, int p_mask) {
	Place place;
	if (p_node->type == P::Node::IDENTIFIER) {
		if (_get_local(p_node)) {
			const Value value = _expression(p_node, p_mask);
			if (_failed()) {
				return place;
			}
			if (value.kind != Value::DATA) {
				_fail(p_node, "changing which object a variable refers to is not supported yet.");
				return place;
			}
			place.kind = Place::SLOTS;
			place.type = value.type;
			for (int i = 0; i < 3; i++) {
				place.slots[i] = value.slots[i];
			}
			return place;
		}
	}

	Value base = frame->self;
	StringName name;
	if (p_node->type == P::Node::IDENTIFIER) {
		name = static_cast<const P::IdentifierNode *>(p_node)->name;
	} else if (p_node->type == P::Node::SUBSCRIPT) {
		const P::SubscriptNode *subscript = static_cast<const P::SubscriptNode *>(p_node);
		if (!subscript->is_attribute) {
			const Value array = _expression(subscript->base, p_mask);
			const Value index = _convert(_expression(subscript->index, p_mask), Variant::INT, subscript->index);
			if (_failed()) {
				return place;
			}
			if (array.kind != Value::ARRAY) {
				_fail(p_node, "changing this element is not supported here.");
				return place;
			}
			place.kind = Place::ELEMENT;
			place.array = array.array;
			place.index = index.slots[0];
			program->arrays[array.array].written = true;
			return place;
		}
		const P::ExpressionNode *owner = subscript->base;
		if (owner->type_constraint.kind == P::DataType::BUILTIN) {
			// One component of a vector.
			place = _place(owner, p_mask);
			const int component = _component_index(subscript->attribute->name, place.type);
			if (!_failed() && (component < 0 || place.kind == Place::ELEMENT)) {
				_fail(p_node, "changing this part of a value is not supported yet.");
			}
			if (_failed()) {
				return place;
			}
			place.type = Variant::NIL; // Marks a single component.
			place.slots[0] = place.slots[component];
			place.cells[0] = place.cells[component];
			return place;
		}
		base = _expression(owner, p_mask);
		name = subscript->attribute->name;
	}
	if (_failed()) {
		return place;
	}

	if (base.kind == Value::SELF) {
		const Value value = _member(base, name, p_node);
		if (_failed()) {
			return place;
		}
		if (value.kind != Value::DATA) {
			_fail(p_node, vformat("changing '%s' is not supported yet.", name));
			return place;
		}
		batch->variables[batch->find_variable(name)].written = true;
		place.kind = Place::SLOTS;
		place.type = value.type;
		for (int i = 0; i < 3; i++) {
			place.slots[i] = value.slots[i];
		}
		return place;
	}
	if (base.kind != Value::SHARED) {
		_fail(p_node, vformat("changing '%s' of another object is not supported here.", name));
		return place;
	}

	Script *script = _get_script(base.object, p_node);
	const int member = script ? ECSProgram::find_member(base.object, name) : -1;
	if (_failed() || member < 0 || !script->tree->has_member(name) || script->tree->get_member(name).type != P::ClassNode::Member::VARIABLE) {
		_fail(p_node, vformat("changing '%s' of another object is not supported yet.", name));
		return place;
	}
	const P::VariableNode *variable = script->tree->get_member(name).variable;
	const P::DataType &type = variable->type_constraint;
	if (variable->is_static || variable->property != P::VariableNode::PROP_NONE || !type.is_hard_type() || type.is_variant()) {
		_fail(p_node, vformat("'%s' has no fixed type, is static, or has a setter.", name));
		return place;
	}
	place.kind = Place::CELLS;
	place.type = type.kind == P::DataType::BUILTIN ? type.builtin_type : (type.kind == P::DataType::ENUM ? Variant::INT : Variant::OBJECT);
	const bool is_object = place.type == Variant::OBJECT;
	const int count = is_object ? 1 : ECSProgram::get_component_count(place.type);
	if (count == 0) {
		_fail(p_node, vformat("changing '%s' is not supported yet.", name));
		return place;
	}
	_mark_written(base.object, name);
	for (int i = 0; i < count; i++) {
		place.cells[i] = _get_cell(base.object, name, member, place.type, i, is_object);
	}
	return place;
}

ECSBatchCompiler::Value ECSBatchCompiler::_read_place(const Place &p_place, int p_mask, const P::Node *p_node) {
	Value result;
	if (_failed()) {
		return result;
	}
	result.kind = Value::DATA;
	const bool component = p_place.type == Variant::NIL && p_place.kind != Place::ELEMENT;
	result.type = component ? Variant::FLOAT : p_place.type;
	if (p_place.kind == Place::ELEMENT) {
		const Variant::Type array_type = program->arrays[p_place.array].type;
		result.type = array_type == Variant::PACKED_INT32_ARRAY ? Variant::INT : (array_type == Variant::PACKED_FLOAT32_ARRAY ? Variant::FLOAT : (array_type == Variant::PACKED_VECTOR2_ARRAY ? Variant::VECTOR2 : Variant::VECTOR3));
	}
	const int count = component ? 1 : ECSProgram::get_component_count(result.type);
	for (int i = 0; i < count; i++) {
		const ECSValueType type = component ? ECSValueType::REAL : ECSProgram::get_value_type(result.type);
		if (p_place.kind == Place::SLOTS) {
			result.slots[i] = p_place.slots[i];
		} else {
			ECSInstruction load;
			load.dst = _new_slot(type);
			if (p_place.kind == Place::CELLS) {
				if (program->cells[p_place.cells[i]].is_object) {
					_fail(p_node, "this reference cannot be read here.");
					return Value();
				}
				load.op = ECSOp::LOAD_CELL;
				load.target = p_place.cells[i];
			} else {
				load.op = ECSOp::LOAD_ARRAY;
				load.target = p_place.array;
				load.component = i;
				load.a = p_place.index;
				load.mask = p_mask;
			}
			_emit_effect(load, p_node);
			result.slots[i] = load.dst;
		}
	}
	if (component) {
		result.slots[0] = _to_float(result.slots[0]);
	}
	return result;
}

void ECSBatchCompiler::_assignment(const P::AssignmentNode *p_node, int p_mask) {
	const int before = effects;
	const Place place = _place(p_node->assignee, p_mask);
	Value value = _expression(p_node->assigned_value, p_mask);
	if (_failed()) {
		return;
	}
	const bool component = place.type == Variant::NIL && place.kind != Place::ELEMENT;
	if (effects != before && (component || place.kind == Place::ELEMENT)) {
		_fail(p_node, "the value changes something while part of the target was already read.");
		return;
	}
	const P::ExpressionNode *target = p_node->assignee;
	while (target->type == P::Node::SUBSCRIPT && static_cast<const P::SubscriptNode *>(target)->base->type_constraint.kind == P::DataType::BUILTIN) {
		target = static_cast<const P::SubscriptNode *>(target)->base;
	}
	if (!_get_local(target)) {
		effects++;
	}

	if (place.type == Variant::OBJECT) {
		if (value.kind != Value::SELF || p_node->operation != P::AssignmentNode::OP_NONE) {
			_fail(p_node, "only the object itself can be stored here yet.");
			return;
		}
		ECSInstruction store;
		store.op = ECSOp::STORE_CELL_OBJECT;
		store.target = place.cells[0];
		store.mask = p_mask;
		program->cells[store.target].written = true;
		_emit_effect(store, p_node);
		return;
	}

	Variant::Type type = component ? Variant::FLOAT : place.type;
	if (place.kind == Place::ELEMENT) {
		const Variant::Type array_type = program->arrays[place.array].type;
		type = array_type == Variant::PACKED_INT32_ARRAY ? Variant::INT : (array_type == Variant::PACKED_FLOAT32_ARRAY ? Variant::FLOAT : (array_type == Variant::PACKED_VECTOR2_ARRAY ? Variant::VECTOR2 : Variant::VECTOR3));
	}

	ECSOp element_op = ECSOp::STORE_ARRAY;
	if (p_node->operation != P::AssignmentNode::OP_NONE) {
		// `counts[cell] += 1` is one instruction, so it needs no ordering with
		// itself. A 32-bit float element would be rounded differently.
		if (place.kind == Place::ELEMENT && p_node->operation == P::AssignmentNode::OP_ADDITION && value.type == type && type != Variant::FLOAT) {
			element_op = ECSOp::ADD_TO_ARRAY;
		} else {
			value = _binary(p_node->variant_op, _read_place(place, p_mask, p_node), value, p_node);
		}
	}
	value = _convert(value, type, p_node);
	if (_failed()) {
		return;
	}
	if (component) {
		value.slots[0] = _to_real(value.slots[0]);
	}
	const int count = component ? 1 : ECSProgram::get_component_count(type);
	for (int i = 0; i < count; i++) {
		ECSInstruction store;
		switch (place.kind) {
			case Place::SLOTS:
				_emit_move(place.slots[i], value.slots[i], p_mask);
				continue;
			case Place::CELLS:
				store.op = ECSOp::STORE_CELL;
				store.a = value.slots[i];
				store.target = place.cells[i];
				program->cells[store.target].written = true;
				break;
			default:
				store.op = element_op;
				store.a = place.index;
				store.b = value.slots[i];
				store.target = place.array;
				store.component = i;
				break;
		}
		store.mask = p_mask;
		_emit_effect(store, p_node);
	}
}

/* Compiling */

void ECSBatchCompiler::_compile_once(const StringName &p_function) {
	program = &batch->program;
	column_slots.clear();
	real_source.clear();
	real_ops.clear();
	constants.clear();
	effects = 0;
	depth = 0;
	found_written = false;

	Value self;
	self.kind = Value::SELF;
	Script *script = _get_script((*objects)[0], nullptr);
	if (!script) {
		return;
	}
	Frame root;
	root.script = script;
	root.self = self;
	frame = &root;
	if (!script->tree->has_function(p_function)) {
		_fail(nullptr, vformat("the script has no function '%s()'.", p_function));
	} else {
		const P::FunctionNode *function = script->tree->get_member(p_function).function;
		LocalVector<Value> arguments;
		if (function->parameters.size() == 1) {
			Value delta;
			delta.kind = Value::DATA;
			delta.type = Variant::FLOAT;
			delta.slots[0] = _new_slot(ECSValueType::FLOAT);
			program->slots[delta.slots[0]].kind = ECSSlot::UNIFORM;
			program->delta_slot = delta.slots[0];
			arguments.push_back(delta);
		}
		_call_function(self, script, function, arguments, -1, nullptr);
	}
	frame = nullptr;
}

bool ECSBatchCompiler::compile(const LocalVector<Object *> &p_objects, const StringName &p_function, bool p_merge, ECSBatchCode &r_code, String &r_error) {
	// Keeps the syntax trees alive.
	GDScriptCache::CompilationScope scope;
	objects = &p_objects;
	batch = &r_code;
	members.clear();
	for (Object *object : p_objects) {
		members.insert(object);
	}
	do {
		r_code = ECSBatchCode();
		error = String();
		_compile_once(p_function);
	} while (found_written);
	if (_failed()) {
		r_error = error;
		return false;
	}
	r_code.program.finish(p_merge);
	return true;
}
