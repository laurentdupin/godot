/**************************************************************************/
/*  ecs_batch_program.h                                                   */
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

#include "core/string/ustring.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "core/variant/variant.h"

class GDScriptInstance;

// A script function compiled for many objects at once. Every instruction runs
// for a block of objects before the next one starts. Vectors are split into
// their components, so instructions only know four kinds of plain values.

enum class ECSValueType : uint8_t {
	BOOL, // uint8_t
	INT, // int64_t, like a script `int`.
	FLOAT, // double, like a script `float`.
	REAL, // float, a component of a vector.
};

enum class ECSOp : uint8_t {
	// Bitwise copy, only for the lanes in the mask if there is one.
	MOVE,
	SELECT, // dst = c ? a : b
	ADD_REAL,
	SUB_REAL,
	MUL_REAL,
	DIV_REAL,
	SQRT_REAL,
	NEG_REAL,
	ADD_FLOAT,
	SUB_FLOAT,
	MUL_FLOAT,
	DIV_FLOAT,
	NEG_FLOAT,
	ABS_FLOAT,
	MIN_FLOAT,
	MAX_FLOAT,
	CLAMP_FLOAT,
	SQRT_FLOAT,
	SIN_FLOAT,
	COS_FLOAT,
	ATAN2_FLOAT,
	ADD_INT,
	SUB_INT,
	MUL_INT,
	NEG_INT,
	MIN_INT,
	MAX_INT,
	CLAMP_INT,
	REAL_TO_FLOAT,
	FLOAT_TO_REAL,
	INT_TO_FLOAT,
	INT_TO_REAL,
	FLOAT_TO_INT,
	EQ_REAL,
	NE_REAL,
	EQ_FLOAT,
	NE_FLOAT,
	LT_FLOAT,
	LE_FLOAT,
	EQ_INT,
	NE_INT,
	LT_INT,
	LE_INT,
	AND,
	OR,
	NOT,
	AND_NOT, // dst = a && !b
	LAST_PURE = AND_NOT,
	SKIP_IF_NONE, // Jumps to `target` when no lane is set in a.
	REPEAT_IF_ANY, // The end of a loop. Jumps back to `target` when a lane is set in a.
	LOAD_SIZE, // dst = arrays[array].size()
	LOAD_ARRAY, // dst = arrays[array][a]
	STORE_ARRAY, // arrays[array][a] = b
	ADD_TO_ARRAY, // arrays[array][a] += b, object after object.
	LOAD_CELL, // dst = cells[cell]
	STORE_CELL, // cells[cell] = a
	STORE_CELL_OBJECT, // cells[cell] = the object itself
	KEEP_SMALLEST, // if (a < cells[cell]) { cells[cell] = a; and up to two more values }
	KEEP_LARGEST,
	ABANDON, // Undo the step when a lane in the mask gets here. `target` is the reason.
};

struct ECSInstruction {
	ECSOp op = ECSOp::MOVE;
	int32_t dst = -1;
	int32_t a = -1;
	int32_t b = -1;
	int32_t c = -1;
	int32_t mask = -1; // -1: all lanes.
	int32_t target = -1; // Jump target, array or cell.
	int32_t component = 0; // Of an array element.
	int32_t extra_cell[2] = { -1, -1 }; // KEEP_*: more cells to set,
	int32_t extra_value[2] = { -1, -1 }; // from these slots. -1 means the object.
	bool or_equal = false; // KEEP_*
	int32_t line = 0;
};

// One value for every object, outside of a step.
struct ECSColumn {
	ECSValueType type = ECSValueType::FLOAT;
	LocalVector<uint8_t> data;

	template <typename T>
	_FORCE_INLINE_ T *ptr() { return (T *)data.ptr(); }
};

struct ECSSlot {
	enum Kind : uint8_t {
		TEMPORARY, // Lives inside one block.
		UNIFORM, // The same for all objects. Filled once per step or once for good.
		COLUMN,
	};
	Kind kind = TEMPORARY;
	ECSValueType type = ECSValueType::FLOAT;
	bool single_write = true; // Never changes once written.
	int32_t column = -1;
	int32_t buffer = -1;
};

// A variable of an object that is not part of the batch.
struct ECSSharedValue {
	ObjectID object;
	StringName name;
	int member = -1; // Index of a script variable, or -1 for an engine property.
	Variant::Type type = Variant::NIL;
	bool is_object = false; // A reference that may be null.
};

struct ECSUniform : public ECSSharedValue {
	int slots[3] = { -1, -1, -1 };
};

struct ECSCell {
	int shared = -1; // Index in shared_cells.
	int component = 0;
	ECSValueType type = ECSValueType::FLOAT;
	bool is_object = false;
	bool written = false;
	union {
		double as_float;
		int64_t as_int; // For objects: -1 means unchanged, else the row.
		float as_real;
		bool as_bool;
	};
	ECSCell() { as_int = 0; }
};

struct ECSArray : public ECSSharedValue {
	bool written = false;
	uint8_t *data = nullptr;
	int64_t size = 0;
	const void *identity = nullptr;
	LocalVector<uint8_t> backup;
};

class ECSProgram {
public:
	static constexpr int BLOCK = 256;

	LocalVector<ECSSlot> slots;
	LocalVector<ECSInstruction> prologue; // Once per step, on uniform values.
	LocalVector<ECSInstruction> code;
	LocalVector<ECSUniform> uniforms;
	LocalVector<ECSSharedValue> shared_cells;
	LocalVector<ECSCell> cells;
	LocalVector<ECSArray> arrays;
	int delta_slot = -1;

	// Parts that must run object after object, because one object reads what the
	// one before it wrote. The value is the end of the part, 0 elsewhere.
	LocalVector<int32_t> ordered_end;
	int ordered_instructions = 0;

	// Set when the batch met something it cannot do, such as a signal or an
	// index outside of an array. Then nothing it did may count.
	PackedStringArray reasons;
	bool abandoned = false;
	String abandoned_reason;

	void set_constant(int p_slot, double p_value);
	void set_constant_int(int p_slot, int64_t p_value);

	// Merges what can be merged, finds the ordered parts and assigns memory.
	void finish(bool p_merge);

	bool begin_step(double p_delta, String &r_error);
	// False when the step was abandoned. Arrays are restored, columns are not.
	bool run(LocalVector<ECSColumn> &p_columns, int p_rows);
	bool can_abandon() const;
	bool end_step(const LocalVector<Object *> &p_objects, String &r_error);

	// Only for an object that surely still has the script of `p_member`.
	static Variant *get_member(Object *p_object, int p_member);
	// Null if the script changed, so that this member is now another one or gone.
	static Variant *find_same_member(Object *p_object, const StringName &p_name, int p_member);
	// Reads a property without running any script code. Not possible for all of them.
	static bool get_engine_property(Object *p_object, const StringName &p_name, Variant &r_value);
	static int find_member(Object *p_object, const StringName &p_name); // -1 if there is none.
	static int get_component_count(Variant::Type p_type);
	static ECSValueType get_value_type(Variant::Type p_type);
	static int get_value_size(ECSValueType p_type);

private:
	LocalVector<uint8_t> memory;
	LocalVector<void *> pointers;
	LocalVector<Pair<int, double>> float_constants;
	LocalVector<Pair<int, int64_t>> int_constants;
	int64_t first_row = 0;

	void _remove_unused();
	void _merge_smallest();
	bool _crosses_loop(int p_from, int p_to) const;
	void _find_ordered_parts();
	void _assign_memory();
	template <typename F>
	static void _for_each_read(const ECSInstruction &p_instruction, F p_function);
	void _fill(int p_slot, double p_float, int64_t p_int);
	void _execute(const ECSInstruction &p_instruction, int p_from, int p_to);
	void _execute_range(int p_begin, int p_end, int p_from, int p_to);
	bool _is_any_set(int p_slot, int p_from, int p_to) const;
};
