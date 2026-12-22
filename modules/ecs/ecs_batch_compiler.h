/**************************************************************************/
/*  ecs_batch_compiler.h                                                  */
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

#include "ecs_batch_program.h"

#include "modules/gdscript/gdscript.h"
#include "modules/gdscript/gdscript_cache.h"
#include "modules/gdscript/gdscript_parser.h"

// A variable of the objects in the batch, moved out of the objects into columns.
struct ECSBatchVariable {
	StringName name;
	int member = -1; // Index of a script variable, or -1 for an engine property.
	Variant::Type type = Variant::NIL;
	int columns[3] = { -1, -1, -1 };
	bool written = false;
};

// `player.take_damage(x)`: a call that may change an object outside of the batch.
// The arguments are kept during the step. The calls happen when it ends.
struct ECSRecordedCall {
	struct Argument {
		bool is_self = false;
		ObjectID object;
		Variant::Type type = Variant::NIL;
		int columns[3] = { -1, -1, -1 };
	};
	ObjectID target;
	StringName method;
	LocalVector<Argument> arguments;
	int mask_column = -1; // -1: every object makes the call.
	int line = 0;
	bool compiled = false;
	String reason; // Why it is not compiled.
	ECSProgram program;
};

// A reference that was followed while compiling. The code is only valid as long
// as it still points to the same object.
struct ECSReference {
	ObjectID holder;
	int member = -1;
	ObjectID value;
};

struct ECSBatchCode {
	LocalVector<ECSColumn> columns;
	LocalVector<ECSBatchVariable> variables;
	LocalVector<int> self_references; // Script variables that hold the same object in the whole batch.
	LocalVector<ECSReference> references;
	ECSProgram program;
	LocalVector<ECSRecordedCall> calls;
	PackedStringArray notes;

	int find_variable(const StringName &p_name) const;
};

// Compiles one function of a script for all objects of a batch. It uses the
// syntax tree of the normal script analyzer. Anything it does not know is an
// error, so that the normal VM is used instead.
class ECSBatchCompiler {
public:
	bool compile(const LocalVector<Object *> &p_objects, const StringName &p_function, bool p_merge, ECSBatchCode &r_code, String &r_error);
	// Adds a variable that the script does not use but the batch needs.
	static int add_variable(ECSBatchCode &r_code, const StringName &p_name, int p_member, Variant::Type p_type, int p_rows);

private:
	using P = GDScriptParser;

	struct Value {
		enum Kind {
			NONE,
			DATA,
			SELF, // The object of this lane.
			SHARED, // An object outside of the batch.
			ARRAY,
		};
		Kind kind = NONE;
		Variant::Type type = Variant::NIL;
		int slots[3] = { -1, -1, -1 };
		Object *object = nullptr;
		int array = -1;
	};

	struct Script {
		String path;
		P::ClassNode *tree = nullptr;
		Ref<GDScriptParserRef> parser;
	};

	struct Frame {
		Value self;
		Script *script = nullptr;
		HashMap<const P::Node *, Value> variables;
		HashSet<const P::Node *> assigned;
		Value result;
		int entry_mask = -1;
		int returned = -1; // Lanes that already left this function.
		bool returned_all = false;
		Variant::Type return_type = Variant::NIL;
	};

	struct Place { // Something that can be assigned to.
		enum Kind {
			NONE,
			SLOTS,
			CELLS,
			ELEMENT,
		};
		Kind kind = NONE;
		Variant::Type type = Variant::NIL;
		int slots[3] = { -1, -1, -1 };
		int cells[3] = { -1, -1, -1 };
		int array = -1;
		int index = -1;
	};

	const LocalVector<Object *> *objects = nullptr;
	ECSBatchCode *batch = nullptr;
	ECSProgram *program = nullptr;
	Frame *frame = nullptr;
	bool applying = false; // Compiling a recorded call, which may change shared objects.
	bool merge = true;
	int depth = 0;
	String error;
	String self_given_away; // The recorded call that received the object itself.
	HashMap<String, Script *> scripts;
	LocalVector<Script *> owned_scripts;
	HashMap<int, int> column_slots;
	HashMap<int, int> real_source; // FLOAT slot -> the REAL slot it was made from.
	struct RealOp {
		ECSOp op;
		int a;
		int b;
	};
	HashMap<int, RealOp> real_ops;
	HashMap<String, int> constants;

	void _fail(const P::Node *p_node, const String &p_message);
	bool _failed() const { return !error.is_empty(); }

	Script *_get_script(Object *p_object, const P::Node *p_node);
	int _get_member_index(Object *p_object, const StringName &p_name) const;

	int _new_slot(ECSValueType p_type);
	int _emit(ECSOp p_op, ECSValueType p_type, int p_a, int p_b = -1, int p_c = -1);
	void _emit_effect(ECSInstruction p_instruction, const P::Node *p_node);
	void _emit_move(int p_dst, int p_src, int p_mask);
	int _emit_skip(int p_mask);
	void _end_skip(int p_skip);
	int _and_mask(int p_mask, int p_condition);
	int _and_not_mask(int p_mask, int p_condition);
	int _constant(double p_value, int64_t p_int, ECSValueType p_type);
	int _to_float(int p_slot);
	int _to_real(int p_slot);
	bool _is_fixed(int p_slot) const;

	Value _constant_value(const Variant &p_value, const P::Node *p_node);
	Value _convert(const Value &p_value, Variant::Type p_type, const P::Node *p_node);
	Value _copy(const Value &p_value);
	int _column_slot(int p_column);
	int _add_column(ECSValueType p_type);
	int _get_cell(Object *p_object, const StringName &p_name, int p_member, Variant::Type p_type, int p_component, bool p_is_object);

	Value _expression(const P::ExpressionNode *p_node, int p_mask);
	Value _member(const Value &p_base, const StringName &p_name, const P::Node *p_node);
	Value _engine_property(const Value &p_base, const StringName &p_name, const P::Node *p_node);
	Value _binary(Variant::Operator p_operator, Value p_left, Value p_right, const P::Node *p_node);
	Value _call(const P::CallNode *p_node, int p_mask, bool p_is_statement);
	Value _call_utility(const StringName &p_name, LocalVector<Value> &p_arguments, const P::Node *p_node, bool &r_found);
	Value _construct(Variant::Type p_type, LocalVector<Value> &p_arguments, const P::Node *p_node);
	Value _call_vector_method(const Value &p_base, const StringName &p_name, LocalVector<Value> &p_arguments, const P::Node *p_node);
	Value _call_function(const Value &p_self, Script *p_script, const P::FunctionNode *p_function, const LocalVector<Value> &p_arguments, int p_mask, const P::Node *p_node);
	void _record_call(const Value &p_target, const StringName &p_method, const LocalVector<Value> &p_arguments, int p_mask, const P::Node *p_node);
	void _compile_recorded_call(ECSRecordedCall &p_call);

	void _find_assigned(const P::SuiteNode *p_suite, HashSet<const P::Node *> &r_assigned) const;
	void _suite(const P::SuiteNode *p_suite, int p_mask);
	void _assignment(const P::AssignmentNode *p_node, int p_mask);
	Place _place(const P::ExpressionNode *p_node, int p_mask);
	Value _read_place(const Place &p_place, int p_mask, const P::Node *p_node);
	void _start_program(ECSProgram *p_program, bool p_applying);

public:
	~ECSBatchCompiler();
};
