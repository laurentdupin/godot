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

ECSBatchCompiler::Script *ECSBatchCompiler::_get_script(Object *p_object, const P::Node *p_node) {
	Ref<GDScript> script = p_object->get_script();
	if (script.is_null() || !p_object->get_script_instance() || p_object->get_script_instance()->is_placeholder()) {
		_fail(p_node, "the object has no CGD or GDScript script.");
		return nullptr;
	}
	if (script->get_base().is_valid() || !script->is_root_script()) {
		_fail(p_node, "scripts that extend another script, and inner classes, are not supported yet.");
		return nullptr;
	}
	const String path = script->get_script_path();
	if (HashMap<String, Script *>::Iterator found = scripts.find(path)) {
		return found->value;
	}
	Error err = OK;
	Ref<GDScriptParserRef> parser = GDScriptCache::get_parser(path, GDScriptParserRef::FULLY_SOLVED, err);
	if (err != OK || parser.is_null()) {
		_fail(p_node, vformat("cannot read the script '%s'.", path));
		return nullptr;
	}
	Script *result = memnew(Script);
	result->path = path;
	result->parser = parser;
	result->tree = parser->get_parser()->get_tree();
	scripts[path] = result;
	owned_scripts.push_back(result);
	return result;
}

int ECSBatchCompiler::_get_member_index(Object *p_object, const StringName &p_name) const {
	Ref<GDScript> script = p_object->get_script();
	const auto found = script->debug_get_member_indices().find(p_name);
	return found ? found->value.index : -1;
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

int ECSBatchCompiler::_add_column(ECSValueType p_type) {
	ECSColumn column;
	column.type = p_type;
	column.data.resize((size_t)objects->size() * ECSProgram::get_value_size(p_type));
	memset(column.data.ptr(), 0, column.data.size());
	batch->columns.push_back(column);
	return batch->columns.size() - 1;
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
	const int member = _get_member_index(object, p_name);
	if (member < 0 || !type.is_hard_type() || type.is_variant()) {
		_fail(p_node, vformat("'%s' has no fixed type.", p_name));
		return Value();
	}

	if (type.kind != P::DataType::BUILTIN && type.kind != P::DataType::ENUM) {
		// A reference to another object.
		Object *first = *ECSProgram::get_member(object, member);
		if (!first) {
			_fail(p_node, vformat("'%s' is null.", p_name));
			return Value();
		}
		if (p_base.kind == Value::SELF) {
			for (Object *other : *objects) {
				if ((Object *)*ECSProgram::get_member(other, member) != first) {
					_fail(p_node, vformat("'%s' is a different object for each one in the batch, which is not supported yet.", p_name));
					return Value();
				}
			}
			if (!batch->self_references.has(member)) {
				batch->self_references.push_back(member);
			}
		} else {
			for (const ECSSharedValue &shared : program->shared_cells) {
				if (shared.object == object->get_instance_id() && shared.member == member) {
					_fail(p_node, vformat("'%s' is read after it was changed.", p_name));
					return Value();
				}
			}
		}
		ECSReference reference;
		reference.holder = object->get_instance_id();
		reference.member = member;
		reference.value = first->get_instance_id();
		batch->references.push_back(reference);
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
		return result;
	}
	if (applying) {
		// It may change while the calls are applied.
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
		int index = batch->find_variable(p_name);
		if (index < 0) {
			index = add_variable(*batch, p_name, -1, Variant::VECTOR3, objects->size());
		}
		for (int i = 0; i < 3; i++) {
			result.slots[i] = _column_slot(batch->variables[index].columns[i]);
		}
		return result;
	}

	// Only properties of engine classes, whose getters do not run script code.
	if (!ClassDB::has_property(p_base.object->get_class_name(), p_name)) {
		_fail(p_node, vformat("'%s' is not a variable or an engine property.", p_name));
		return Value();
	}
	const Variant value = p_base.object->get(p_name);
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
			const P::Node *source = nullptr;
			switch (identifier->source) {
				case P::IdentifierNode::FUNCTION_PARAMETER:
					source = identifier->parameter_source;
					break;
				case P::IdentifierNode::LOCAL_VARIABLE:
					source = identifier->variable_source;
					break;
				case P::IdentifierNode::MEMBER_VARIABLE:
				case P::IdentifierNode::INHERITED_VARIABLE:
					return _member(frame->self, identifier->name, p_node);
				default:
					break;
			}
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
			const Value left = _expression(binary->left_operand, p_mask);
			if (_failed()) {
				return Value();
			}
			if (is_and || binary->operation == P::BinaryOpNode::OP_LOGIC_OR) {
				if (left.type != Variant::BOOL) {
					_fail(p_node, "only bool values are supported here yet.");
					return Value();
				}
				// The right side only runs where the left side does not decide.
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
				result.slots[0] = _emit(is_and ? ECSOp::AND : ECSOp::OR, ECSValueType::BOOL, left.slots[0], right.slots[0]);
				return result;
			}
			const Value right = _expression(binary->right_operand, p_mask);
			return _binary(binary->variant_op, left, right, p_node);
		}

		case P::Node::TERNARY_OPERATOR: {
			const P::TernaryOpNode *ternary = static_cast<const P::TernaryOpNode *>(p_node);
			const Value condition = _expression(ternary->condition, p_mask);
			if (_failed()) {
				return Value();
			}
			if (condition.type != Variant::BOOL) {
				_fail(p_node, "only a bool condition is supported yet.");
				return Value();
			}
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
			for (int i = 0; i < ECSProgram::get_component_count(result.type); i++) {
				result.slots[i] = _emit(ECSOp::SELECT, ECSProgram::get_value_type(result.type), if_true.slots[i], if_false.slots[i], condition.slots[0]);
			}
			return result;
		}

		case P::Node::CALL:
			return _call(static_cast<const P::CallNode *>(p_node), p_mask, false);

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

ECSBatchCompiler::Value ECSBatchCompiler::_call(const P::CallNode *p_node, int p_mask, bool p_is_statement) {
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
	for (const P::ExpressionNode *argument : p_node->arguments) {
		arguments.push_back(_expression(argument, p_mask));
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
		_fail(p_node, vformat("the engine function '%s()' is not available in a batch yet.", name));
		return Value();
	}
	if (!applying && base.kind == Value::SHARED && p_is_statement) {
		_record_call(base, name, arguments, p_mask, p_node);
		return Value();
	}
	return _call_function(base, script, script->tree->get_member(name).function, arguments, p_mask, p_node);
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
		inner.variables[parameter] = value;
	}

	Frame *outer = frame;
	frame = &inner;
	depth++;
	inner.entry_mask = p_mask;
	for (const P::Node *statement : p_function->body->statements) {
		if (statement->type == P::Node::IF && inner.returned < 0) {
			const P::IfNode *branch = static_cast<const P::IfNode *>(statement);
			if (_contains_return(branch->true_block) || _contains_return(branch->false_block)) {
				inner.returned = _new_slot(ECSValueType::BOOL);
				program->slots[inner.returned].single_write = false;
				_emit_move(inner.returned, _constant(0, 0, ECSValueType::BOOL), -1);
			}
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
		} else if (statement->type == P::Node::ASSIGNMENT) {
			const P::ExpressionNode *target = static_cast<const P::AssignmentNode *>(statement)->assignee;
			while (target->type == P::Node::SUBSCRIPT) {
				target = static_cast<const P::SubscriptNode *>(target)->base;
			}
			if (target->type == P::Node::IDENTIFIER) {
				const P::IdentifierNode *identifier = static_cast<const P::IdentifierNode *>(target);
				if (identifier->source == P::IdentifierNode::LOCAL_VARIABLE) {
					r_assigned.insert(identifier->variable_source);
				} else if (identifier->source == P::IdentifierNode::FUNCTION_PARAMETER) {
					r_assigned.insert(identifier->parameter_source);
				}
			}
		}
	}
}

void ECSBatchCompiler::_suite(const P::SuiteNode *p_suite, int p_mask) {
	int mask = p_mask;
	LocalVector<int> skips;
	for (const P::Node *statement : p_suite->statements) {
		if (_failed() || frame->returned_all) {
			break;
		}
		bool may_return = false;
		switch (statement->type) {
			case P::Node::PASS:
			case P::Node::CONSTANT:
				break;

			case P::Node::VARIABLE: {
				const P::VariableNode *variable = static_cast<const P::VariableNode *>(statement);
				const P::DataType &type = variable->type_constraint;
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
				frame->variables[variable] = value;
			} break;

			case P::Node::ASSIGNMENT:
				_assignment(static_cast<const P::AssignmentNode *>(statement), mask);
				break;

			case P::Node::CALL:
				_call(static_cast<const P::CallNode *>(statement), mask, true);
				break;

			case P::Node::IF: {
				const P::IfNode *branch = static_cast<const P::IfNode *>(statement);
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
				may_return = _contains_return(branch->true_block) || _contains_return(branch->false_block);
			} break;

			case P::Node::RETURN: {
				const P::ReturnNode *node = static_cast<const P::ReturnNode *>(statement);
				if (node->return_value && !node->void_return) {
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
			} break;

			default:
				_fail(statement, "this kind of statement is not supported yet.");
				break;
		}
		if (statement->type == P::Node::RETURN) {
			break; // Nothing after it can run.
		}
		if (may_return && !_failed() && !frame->returned_all) {
			// Leave out the objects that returned inside this `if`.
			mask = _and_not_mask(mask, frame->returned);
			skips.push_back(_emit_skip(mask));
		}
	}
	for (int skip : skips) {
		_end_skip(skip);
	}
}

ECSBatchCompiler::Place ECSBatchCompiler::_place(const P::ExpressionNode *p_node, int p_mask) {
	Place place;
	if (p_node->type == P::Node::IDENTIFIER) {
		const P::IdentifierNode *identifier = static_cast<const P::IdentifierNode *>(p_node);
		if (identifier->source == P::IdentifierNode::LOCAL_VARIABLE || identifier->source == P::IdentifierNode::FUNCTION_PARAMETER) {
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
			if (array.kind != Value::ARRAY || !applying) {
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
		if (applying) {
			_fail(p_node, "a recorded call changes the object that made it.");
			return place;
		}
		const Value value = _member(base, name, p_node);
		if (_failed()) {
			return place;
		}
		if (value.kind != Value::DATA) {
			_fail(p_node, vformat("changing '%s' is not supported yet.", name));
			return place;
		}
		if (!self_given_away.is_empty()) {
			_fail(p_node, vformat("'%s' changes after '%s()' received the object.", name, self_given_away));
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
	if (base.kind != Value::SHARED || !applying) {
		_fail(p_node, vformat("changing '%s' of another object is not supported here.", name));
		return place;
	}

	Script *script = _get_script(base.object, p_node);
	const int member = _get_member_index(base.object, name);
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
	const Place place = _place(p_node->assignee, p_mask);
	Value value = _expression(p_node->assigned_value, p_mask);
	if (_failed()) {
		return;
	}
	const bool component = place.type == Variant::NIL && place.kind != Place::ELEMENT;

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

/* Recorded calls */

void ECSBatchCompiler::_record_call(const Value &p_target, const StringName &p_method, const LocalVector<Value> &p_arguments, int p_mask, const P::Node *p_node) {
	ECSRecordedCall call;
	call.target = p_target.object->get_instance_id();
	call.method = p_method;
	call.line = p_node->start_line;
	for (const Value &value : p_arguments) {
		ECSRecordedCall::Argument argument;
		switch (value.kind) {
			case Value::SELF:
				argument.is_self = true;
				self_given_away = p_method;
				break;
			case Value::SHARED:
				argument.object = value.object->get_instance_id();
				break;
			case Value::DATA:
				argument.type = value.type;
				for (int i = 0; i < ECSProgram::get_component_count(value.type); i++) {
					argument.columns[i] = _add_column(ECSProgram::get_value_type(value.type));
					_emit_move(_column_slot(argument.columns[i]), value.slots[i], p_mask);
				}
				break;
			default:
				_fail(p_node, "this argument is not supported yet.");
				return;
		}
		call.arguments.push_back(argument);
	}
	if (p_mask >= 0) {
		call.mask_column = _add_column(ECSValueType::BOOL);
		_emit_move(_column_slot(call.mask_column), p_mask, -1);
	}
	batch->calls.push_back(call);
}

void ECSBatchCompiler::_start_program(ECSProgram *p_program, bool p_applying) {
	program = p_program;
	applying = p_applying;
	column_slots.clear();
	real_source.clear();
	real_ops.clear();
	constants.clear();
	program->delta_slot = -1;
}

void ECSBatchCompiler::_compile_recorded_call(ECSRecordedCall &p_call) {
	Object *target = ObjectDB::get_instance(p_call.target);
	_start_program(&p_call.program, true);
	Script *script = _get_script(target, nullptr);
	if (script) {
		Value self;
		self.kind = Value::SHARED;
		self.object = target;
		LocalVector<Value> arguments;
		for (const ECSRecordedCall::Argument &argument : p_call.arguments) {
			Value value;
			if (argument.is_self) {
				value.kind = Value::SELF;
			} else if (argument.type == Variant::NIL) {
				value.kind = Value::SHARED;
				value.object = ObjectDB::get_instance(argument.object);
			} else {
				value.kind = Value::DATA;
				value.type = argument.type;
				for (int i = 0; i < ECSProgram::get_component_count(argument.type); i++) {
					value.slots[i] = _column_slot(argument.columns[i]);
				}
			}
			arguments.push_back(value);
		}
		const int mask = p_call.mask_column >= 0 ? _column_slot(p_call.mask_column) : -1;
		p_call.program.initial_mask = mask;
		Frame root;
		root.script = script;
		root.self = self;
		frame = &root;
		_call_function(self, script, script->tree->get_member(p_call.method).function, arguments, mask, nullptr);
		frame = nullptr;
	}
	p_call.compiled = !_failed();
	p_call.reason = error;
	error = String();
	if (p_call.compiled) {
		p_call.program.finish(merge);
	}
}

bool ECSBatchCompiler::compile(const LocalVector<Object *> &p_objects, const StringName &p_function, bool p_merge, ECSBatchCode &r_code, String &r_error) {
	// Keeps the syntax trees alive.
	GDScriptCache::CompilationScope scope;
	objects = &p_objects;
	batch = &r_code;
	merge = p_merge;

	_start_program(&r_code.program, false);
	Value self;
	self.kind = Value::SELF;
	Script *script = _get_script(p_objects[0], nullptr);
	if (script) {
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
	if (_failed()) {
		r_error = error;
		return false;
	}
	r_code.program.finish(merge);

	for (ECSRecordedCall &call : r_code.calls) {
		_compile_recorded_call(call);
	}

	// Compiled calls run one after the other for the whole batch. That is only
	// right when no other call uses what they change.
	auto changes = [](const ECSProgram &p_program, HashSet<String> &r_read, HashSet<String> &r_written) {
		for (const ECSCell &cell : p_program.cells) {
			const ECSSharedValue &shared = p_program.shared_cells[cell.shared];
			(cell.written ? r_written : r_read).insert(itos(shared.object) + ":" + String(shared.name));
		}
		for (const ECSArray &array : p_program.arrays) {
			(array.written ? r_written : r_read).insert(itos(array.object) + ":" + String(array.name));
		}
		for (const ECSUniform &uniform : p_program.uniforms) {
			r_read.insert(itos(uniform.object) + ":" + String(uniform.name));
		}
	};
	for (uint32_t i = 0; i < r_code.calls.size(); i++) {
		for (uint32_t j = 0; j < r_code.calls.size(); j++) {
			ECSRecordedCall &call = r_code.calls[i];
			const ECSRecordedCall &other = r_code.calls[j];
			if (i == j || !call.compiled) {
				continue;
			}
			bool conflict = !other.compiled && other.target == call.target;
			if (other.compiled) {
				HashSet<String> read, written, other_read, other_written;
				changes(call.program, read, written);
				changes(other.program, other_read, other_written);
				for (const String &E : written) {
					conflict = conflict || other_read.has(E) || other_written.has(E);
				}
			}
			if (conflict) {
				call.compiled = false;
				call.reason = vformat("'%s()' uses the same variables and must run in between.", other.method);
				i = 0; // Another call may now conflict with this one.
				j = -1;
			}
		}
	}

	HashSet<String> main_read, main_written;
	changes(r_code.program, main_read, main_written);
	for (const ECSRecordedCall &call : r_code.calls) {
		HashSet<String> read, written;
		changes(call.program, read, written);
		for (const String &E : written) {
			if (call.compiled && main_read.has(E)) {
				r_code.notes.push_back(vformat("'%s' is read before '%s()' changes it for any object. A normal scene mixes both.", E.get_slicec(':', 1), call.method));
			}
		}
	}
	return true;
}
