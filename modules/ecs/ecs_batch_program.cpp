/**************************************************************************/
/*  ecs_batch_program.cpp                                                 */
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

#include "ecs_batch_program.h"

#include "core/math/math_funcs.h"
#include "core/object/class_db.h"
#include "core/object/object.h"
#include "core/variant/variant_internal.h"
#include "modules/gdscript/gdscript.h"
#include "scene/2d/node_2d.h"
#include "scene/3d/node_3d.h"

int ECSProgram::get_component_count(Variant::Type p_type) {
	switch (p_type) {
		case Variant::BOOL:
		case Variant::INT:
		case Variant::FLOAT:
			return 1;
		case Variant::VECTOR2:
			return 2;
		case Variant::VECTOR3:
			return 3;
		default:
			return 0;
	}
}

ECSValueType ECSProgram::get_value_type(Variant::Type p_type) {
	switch (p_type) {
		case Variant::BOOL:
			return ECSValueType::BOOL;
		case Variant::INT:
			return ECSValueType::INT;
		case Variant::FLOAT:
			return ECSValueType::FLOAT;
		default:
			return ECSValueType::REAL;
	}
}

int ECSProgram::get_value_size(ECSValueType p_type) {
	switch (p_type) {
		case ECSValueType::BOOL:
			return 1;
		case ECSValueType::REAL:
			return 4;
		default:
			return 8;
	}
}

Variant *ECSProgram::get_member(Object *p_object, int p_member) {
	GDScriptInstance *instance = static_cast<GDScriptInstance *>(p_object->get_script_instance());
	return instance->get_member_ptr(p_member);
}

int ECSProgram::find_member(Object *p_object, const StringName &p_name) {
	ScriptInstance *instance = p_object->get_script_instance();
	Ref<GDScript> script = instance && !instance->is_placeholder() ? instance->get_script() : Ref<Script>();
	if (script.is_null()) {
		return -1;
	}
	const auto found = script->debug_get_member_indices().find(p_name);
	return found ? found->value.index : -1;
}

Variant *ECSProgram::find_same_member(Object *p_object, const StringName &p_name, int p_member) {
	return find_member(p_object, p_name) == p_member ? get_member(p_object, p_member) : nullptr;
}

bool ECSProgram::get_engine_property(Object *p_object, const StringName &p_name, Variant &r_value) {
	// These could answer in place of the engine.
	const ScriptInstance *instance = p_object->get_script_instance();
	const ClassDB::APIType api = ClassDB::get_api_type(p_object->get_class_name());
	if (api == ClassDB::API_EXTENSION || api == ClassDB::API_EDITOR_EXTENSION || (instance && instance->has_method(SNAME("_get")))) {
		return false;
	}
	if (const Node3D *node = Object::cast_to<Node3D>(p_object)) {
		if (p_name == SNAME("position")) {
			r_value = node->get_position();
		} else if (p_name == SNAME("rotation")) {
			r_value = node->get_rotation();
		} else if (p_name == SNAME("rotation_degrees")) {
			r_value = node->get_rotation_degrees();
		} else if (p_name == SNAME("scale")) {
			r_value = node->get_scale();
		} else if (p_name == SNAME("global_position")) {
			r_value = node->get_global_position();
		} else if (p_name == SNAME("global_rotation")) {
			r_value = node->get_global_rotation();
		} else if (p_name == SNAME("global_rotation_degrees")) {
			r_value = node->get_global_rotation_degrees();
		} else if (p_name == SNAME("visible")) {
			r_value = node->is_visible();
		} else {
			return false;
		}
		return true;
	}
	if (const Node2D *node = Object::cast_to<Node2D>(p_object)) {
		if (p_name == SNAME("position")) {
			r_value = node->get_position();
		} else if (p_name == SNAME("rotation")) {
			r_value = node->get_rotation();
		} else if (p_name == SNAME("scale")) {
			r_value = node->get_scale();
		} else if (p_name == SNAME("global_position")) {
			r_value = node->get_global_position();
		} else if (p_name == SNAME("global_rotation")) {
			r_value = node->get_global_rotation();
		} else if (p_name == SNAME("visible")) {
			r_value = node->is_visible();
		} else {
			return false;
		}
		return true;
	}
	return false;
}

/* Preparing */

void ECSProgram::set_constant(int p_slot, double p_value) {
	float_constants.push_back(Pair<int, double>(p_slot, p_value));
}

void ECSProgram::set_constant_int(int p_slot, int64_t p_value) {
	int_constants.push_back(Pair<int, int64_t>(p_slot, p_value));
}

template <typename F>
void ECSProgram::_for_each_read(const ECSInstruction &p_instruction, F p_function) {
	for (int32_t slot : { p_instruction.a, p_instruction.b, p_instruction.c, p_instruction.mask, p_instruction.extra_value[0], p_instruction.extra_value[1] }) {
		if (slot >= 0) {
			p_function(slot);
		}
	}
	// A masked move keeps the other lanes, so it also reads its target.
	if (p_instruction.op == ECSOp::MOVE && p_instruction.mask >= 0) {
		p_function(p_instruction.dst);
	}
}

void ECSProgram::_remove_unused() {
	LocalVector<bool> used;
	used.resize(slots.size());
	for (bool &E : used) {
		E = false;
	}
	LocalVector<bool> keep;
	keep.resize(code.size());
	bool changed = true;
	// A variable may be written by several masked moves, so repeat until stable.
	while (changed) {
		changed = false;
		for (int i = (int)code.size() - 1; i >= 0; i--) {
			const ECSInstruction &in = code[i];
			const bool removable = in.op <= ECSOp::LAST_PURE || in.op == ECSOp::LOAD_CELL || in.op == ECSOp::LOAD_SIZE;
			keep[i] = !removable || slots[in.dst].kind == ECSSlot::COLUMN || used[in.dst];
			if (keep[i]) {
				_for_each_read(in, [&](int p_slot) {
					if (!used[p_slot]) {
						used[p_slot] = true;
						changed = true;
					}
				});
			}
		}
	}

	LocalVector<int> new_index;
	LocalVector<ECSInstruction> kept;
	for (uint32_t i = 0; i < code.size(); i++) {
		new_index.push_back(kept.size());
		if (keep[i]) {
			kept.push_back(code[i]);
		}
	}
	new_index.push_back(kept.size());
	for (ECSInstruction &in : kept) {
		if (in.op == ECSOp::SKIP_IF_NONE || in.op == ECSOp::REPEAT_IF_ANY) {
			in.target = new_index[in.target];
		}
	}
	code = kept;
}

// Whether a loop starts or ends between two instructions.
bool ECSProgram::_crosses_loop(int p_from, int p_to) const {
	for (int i = 0; i < (int)code.size(); i++) {
		if (code[i].op == ECSOp::REPEAT_IF_ANY && ((i >= p_from && i < p_to) || (code[i].target > p_from && code[i].target <= p_to))) {
			return true;
		}
	}
	return false;
}

// Recognises `if (value < smallest) { smallest = value; ... }`, where the rest
// of the block only stores up to two more values.
void ECSProgram::_merge_smallest() {
	for (uint32_t i = 0; i < code.size(); i++) {
		if (code[i].op != ECSOp::SKIP_IF_NONE) {
			continue;
		}
		const int end = code[i].target;
		const int stores = end - (int)i - 1;
		if (stores < 1 || stores > 3) {
			continue;
		}
		const int condition_slot = code[i].a;
		int outer_mask = -1;
		int compare = -1;
		int load = -1;
		int combine = -1;
		for (int j = (int)i - 1; j >= 0; j--) {
			if (code[j].dst == condition_slot) {
				if (code[j].op == ECSOp::AND && combine < 0) {
					combine = j;
				} else {
					compare = j;
				}
				break;
			}
		}
		if (combine >= 0) {
			outer_mask = code[combine].a;
			for (int j = combine - 1; j >= 0; j--) {
				if (code[j].dst == code[combine].b) {
					compare = j;
					break;
				}
			}
		}
		if (compare < 0 || (code[compare].op != ECSOp::LT_FLOAT && code[compare].op != ECSOp::LE_FLOAT)) {
			continue;
		}
		for (int j = compare - 1; j >= 0; j--) {
			if (code[j].op == ECSOp::LOAD_CELL && (code[j].dst == code[compare].a || code[j].dst == code[compare].b)) {
				load = j;
				break;
			}
		}
		if (load < 0 || _crosses_loop(load, end)) {
			continue;
		}
		const bool smallest = code[load].dst == code[compare].b;
		const int value = smallest ? code[compare].a : code[compare].b;
		const int cell = code[load].target;

		ECSInstruction merged;
		merged.op = smallest ? ECSOp::KEEP_SMALLEST : ECSOp::KEEP_LARGEST;
		merged.a = value;
		merged.mask = outer_mask;
		merged.target = cell;
		merged.or_equal = code[compare].op == ECSOp::LE_FLOAT;
		merged.line = code[i].line;
		bool matches = true;
		bool stores_value = false;
		int extra = 0;
		for (int j = (int)i + 1; j < end && matches; j++) {
			const ECSInstruction &store = code[j];
			if (store.mask != condition_slot) {
				matches = false;
			} else if (store.op == ECSOp::STORE_CELL && store.target == cell && store.a == value) {
				stores_value = true;
			} else if (store.op == ECSOp::STORE_CELL && (store.a == code[load].dst || store.a == code[compare].dst || store.a == condition_slot)) {
				matches = false; // It needs a value that would no longer exist.
			} else if ((store.op == ECSOp::STORE_CELL || store.op == ECSOp::STORE_CELL_OBJECT) && store.target != cell && extra < 2) {
				merged.extra_cell[extra] = store.target;
				merged.extra_value[extra++] = store.op == ECSOp::STORE_CELL ? store.a : -1;
			} else {
				matches = false;
			}
		}
		// Nothing else may use these cells or the temporaries that go away.
		for (int j = 0; j < (int)code.size() && matches; j++) {
			if (j == load || j == compare || j == combine || (j >= (int)i && j < end)) {
				continue;
			}
			const ECSInstruction &other = code[j];
			if (other.op == ECSOp::LOAD_CELL || other.op == ECSOp::STORE_CELL || other.op == ECSOp::STORE_CELL_OBJECT || other.op == ECSOp::KEEP_SMALLEST || other.op == ECSOp::KEEP_LARGEST) {
				matches = other.target != cell && other.target != merged.extra_cell[0] && other.target != merged.extra_cell[1];
			}
			_for_each_read(other, [&](int p_slot) {
				if (p_slot == code[load].dst || p_slot == code[compare].dst || p_slot == condition_slot) {
					matches = false;
				}
			});
		}
		if (!matches || !stores_value) {
			continue;
		}

		LocalVector<ECSInstruction> result;
		LocalVector<int> new_index;
		for (int j = 0; j < (int)code.size(); j++) {
			new_index.push_back(result.size());
			if (j == (int)i) {
				result.push_back(merged);
			} else if (j != load && j != compare && j != combine && (j < (int)i || j >= end)) {
				result.push_back(code[j]);
			}
		}
		new_index.push_back(result.size());
		for (ECSInstruction &in : result) {
			if (in.op == ECSOp::SKIP_IF_NONE || in.op == ECSOp::REPEAT_IF_ANY) {
				in.target = new_index[in.target];
			}
		}
		code = result;
		i = 0;
	}
}

void ECSProgram::_find_ordered_parts() {
	const int count = code.size();
	struct Part {
		int begin = -1;
		int end = -1;
		bool written = false;
		bool any_order = true; // Adding whole numbers gives the same sum in any order.
		void add(int p_index, bool p_write, bool p_any_order = false) {
			begin = begin < 0 ? p_index : begin;
			end = p_index + 1;
			written = written || p_write;
			any_order = any_order && p_any_order;
		}
	};
	// A cell, or one component of an array, is used by a part of the code.
	LocalVector<Part> cell_parts;
	cell_parts.resize(cells.size());
	LocalVector<Part> array_parts;
	array_parts.resize(arrays.size() * 3);
	for (int i = 0; i < count; i++) {
		const ECSInstruction &in = code[i];
		switch (in.op) {
			case ECSOp::LOAD_CELL:
				cell_parts[in.target].add(i, false);
				break;
			case ECSOp::KEEP_SMALLEST:
			case ECSOp::KEEP_LARGEST:
				for (int cell : in.extra_cell) {
					if (cell >= 0) {
						cell_parts[cell].add(i, true);
					}
				}
				[[fallthrough]];
			case ECSOp::STORE_CELL:
			case ECSOp::STORE_CELL_OBJECT:
				cell_parts[in.target].add(i, true);
				break;
			case ECSOp::LOAD_ARRAY:
				array_parts[in.target * 3 + in.component].add(i, false);
				break;
			case ECSOp::STORE_ARRAY:
			case ECSOp::ADD_TO_ARRAY:
				array_parts[in.target * 3 + in.component].add(i, true, in.op == ECSOp::ADD_TO_ARRAY && arrays[in.target].type == Variant::PACKED_INT32_ARRAY);
				break;
			default:
				break;
		}
	}

	LocalVector<bool> ordered;
	ordered.resize(count);
	for (bool &E : ordered) {
		E = false;
	}
	LocalVector<Part> parts;
	for (const LocalVector<Part> *list : { &cell_parts, &array_parts }) {
		for (const Part &part : *list) {
			// A single instruction already goes object after object, but not in
			// a loop: there the first object must finish all its turns first.
			bool repeats = false;
			for (int i = part.end - 1; i < count && part.written; i++) {
				repeats = repeats || (code[i].op == ECSOp::REPEAT_IF_ANY && code[i].target <= part.begin);
			}
			if (part.written && !part.any_order && (part.end - part.begin > 1 || repeats)) {
				parts.push_back(part);
			}
		}
	}
	// Join parts that overlap, and never cut an `if` or a loop in two.
	bool changed = true;
	while (changed) {
		changed = false;
		for (uint32_t i = 0; i < parts.size(); i++) {
			for (int j = 0; j < count; j++) {
				if (code[j].op == ECSOp::REPEAT_IF_ANY) {
					const int begin = code[j].target;
					const bool contained = parts[i].begin <= begin && parts[i].end > j;
					if (!contained && begin < parts[i].end && j >= parts[i].begin) {
						parts[i].begin = MIN(parts[i].begin, begin);
						parts[i].end = MAX(parts[i].end, j + 1);
						changed = true;
					}
				}
				if (code[j].op != ECSOp::SKIP_IF_NONE) {
					continue;
				}
				const int target = code[j].target;
				const bool skip_inside = j >= parts[i].begin && j < parts[i].end;
				const bool overlaps = j < parts[i].end && target > parts[i].begin;
				const bool part_inside = j < parts[i].begin && target >= parts[i].end;
				if (overlaps && !part_inside && !(skip_inside && target <= parts[i].end)) {
					parts[i].begin = MIN(parts[i].begin, j);
					parts[i].end = MAX(parts[i].end, target);
					changed = true;
				}
			}
			for (uint32_t k = i + 1; k < parts.size(); k++) {
				if (parts[k].begin < parts[i].end && parts[i].begin < parts[k].end) {
					parts[i].begin = MIN(parts[i].begin, parts[k].begin);
					parts[i].end = MAX(parts[i].end, parts[k].end);
					parts.remove_at(k);
					k--;
					changed = true;
				}
			}
		}
	}

	ordered_end.resize(count);
	for (int32_t &E : ordered_end) {
		E = 0;
	}
	ordered_instructions = 0;
	for (const Part &part : parts) {
		ordered_end[part.begin] = part.end;
		ordered_instructions += part.end - part.begin;
	}
}

void ECSProgram::_assign_memory() {
	struct Use {
		int first = -1;
		int last = -1;
	};
	LocalVector<Use> uses;
	uses.resize(slots.size());
	int part_begin = 0;
	int part_end = 0;
	for (int i = 0; i < (int)code.size(); i++) {
		if (ordered_end[i] > 0) {
			part_begin = i;
			part_end = ordered_end[i];
		}
		// Inside an ordered part the instructions repeat, so a value must keep
		// its place for the whole part.
		const int first = i < part_end ? part_begin : i;
		const int last = i < part_end ? part_end - 1 : i;
		auto use = [&](int p_slot) {
			uses[p_slot].first = uses[p_slot].first < 0 ? first : uses[p_slot].first;
			uses[p_slot].last = last;
		};
		_for_each_read(code[i], use);
		if (code[i].dst >= 0) {
			use(code[i].dst);
		}
	}

	// The same for a value that enters or leaves a loop.
	bool changed = true;
	while (changed) {
		changed = false;
		for (int i = 0; i < (int)code.size(); i++) {
			if (code[i].op != ECSOp::REPEAT_IF_ANY) {
				continue;
			}
			const int begin = code[i].target;
			for (Use &use : uses) {
				const bool overlaps = use.first >= 0 && use.first <= i && use.last >= begin;
				const bool crosses = use.first < begin || use.last > i;
				if (overlaps && crosses && (use.first > begin || use.last < i)) {
					use.first = MIN(use.first, begin);
					use.last = MAX(use.last, i);
					changed = true;
				}
			}
		}
	}

	int buffer_count = 0;
	for (ECSSlot &slot : slots) {
		if (slot.kind == ECSSlot::UNIFORM) {
			slot.buffer = buffer_count++;
		}
	}
	LocalVector<int> free_buffers;
	LocalVector<LocalVector<int>> starting;
	LocalVector<LocalVector<int>> ending;
	starting.resize(code.size());
	ending.resize(code.size());
	for (uint32_t i = 0; i < slots.size(); i++) {
		if (slots[i].kind == ECSSlot::TEMPORARY && uses[i].first >= 0) {
			starting[uses[i].first].push_back(i);
			ending[uses[i].last].push_back(i);
		}
	}
	for (uint32_t i = 0; i < code.size(); i++) {
		for (int slot : starting[i]) {
			if (free_buffers.is_empty()) {
				slots[slot].buffer = buffer_count++;
			} else {
				slots[slot].buffer = free_buffers[free_buffers.size() - 1];
				free_buffers.resize(free_buffers.size() - 1);
			}
		}
		for (int slot : ending[i]) {
			free_buffers.push_back(slots[slot].buffer);
		}
	}

	const size_t buffer_size = BLOCK * 8;
	memory.resize(buffer_count * buffer_size + 64);
	memset(memory.ptr(), 0, memory.size());
	uint8_t *start = (uint8_t *)(((uintptr_t)memory.ptr() + 63) & ~(uintptr_t)63);
	pointers.resize(slots.size());
	for (uint32_t i = 0; i < slots.size(); i++) {
		pointers[i] = slots[i].buffer >= 0 ? start + slots[i].buffer * buffer_size : nullptr;
	}
	for (const Pair<int, double> &E : float_constants) {
		_fill(E.first, E.second, 0);
	}
	for (const Pair<int, int64_t> &E : int_constants) {
		_fill(E.first, 0.0, E.second);
	}
}

void ECSProgram::finish(bool p_merge) {
	_remove_unused();
	if (p_merge) {
		_merge_smallest();
	}
	_find_ordered_parts();
	_assign_memory();
}

/* Running */

void ECSProgram::_fill(int p_slot, double p_float, int64_t p_int) {
	void *to = pointers[p_slot];
	for (int i = 0; i < BLOCK; i++) {
		switch (slots[p_slot].type) {
			case ECSValueType::BOOL:
				((uint8_t *)to)[i] = p_int != 0;
				break;
			case ECSValueType::INT:
				((int64_t *)to)[i] = p_int;
				break;
			case ECSValueType::FLOAT:
				((double *)to)[i] = p_float;
				break;
			case ECSValueType::REAL:
				((float *)to)[i] = (float)p_float;
				break;
		}
	}
}

bool ECSProgram::_is_any_set(int p_slot, int p_from, int p_to) const {
	const uint8_t *values = (const uint8_t *)pointers[p_slot];
	uint8_t any = 0;
	for (int i = p_from; i < p_to; i++) {
		any |= values[i];
	}
	return any != 0;
}

template <typename D, typename A, typename F>
static _FORCE_INLINE_ void _map(void *r_dst, const void *p_a, int p_from, int p_to, F p_function) {
	D *d = (D *)r_dst;
	const A *a = (const A *)p_a;
	for (int i = p_from; i < p_to; i++) {
		d[i] = p_function(a[i]);
	}
}

template <typename D, typename A, typename F>
static _FORCE_INLINE_ void _map2(void *r_dst, const void *p_a, const void *p_b, int p_from, int p_to, F p_function) {
	D *d = (D *)r_dst;
	const A *a = (const A *)p_a;
	const A *b = (const A *)p_b;
	for (int i = p_from; i < p_to; i++) {
		d[i] = p_function(a[i], b[i]);
	}
}

template <typename T>
static _FORCE_INLINE_ void _clamp(void *r_dst, const void *p_a, const void *p_b, const void *p_c, int p_from, int p_to) {
	T *d = (T *)r_dst;
	const T *a = (const T *)p_a;
	const T *b = (const T *)p_b;
	const T *c = (const T *)p_c;
	for (int i = p_from; i < p_to; i++) {
		d[i] = a[i] < b[i] ? b[i] : (a[i] > c[i] ? c[i] : a[i]);
	}
}

template <typename T>
static _FORCE_INLINE_ void _select(void *r_dst, const void *p_a, const void *p_b, const uint8_t *p_condition, int p_from, int p_to) {
	T *d = (T *)r_dst;
	const T *a = (const T *)p_a;
	const T *b = (const T *)p_b;
	for (int i = p_from; i < p_to; i++) {
		d[i] = p_condition[i] ? a[i] : b[i];
	}
}

template <typename T>
static _FORCE_INLINE_ void _move(void *r_dst, const void *p_a, const uint8_t *p_mask, int p_from, int p_to) {
	T *d = (T *)r_dst;
	const T *a = (const T *)p_a;
	if (!p_mask) {
		memmove(d + p_from, a + p_from, sizeof(T) * (p_to - p_from));
		return;
	}
	for (int i = p_from; i < p_to; i++) {
		d[i] = p_mask[i] ? a[i] : d[i];
	}
}

// S is how the array stores a value, V how a script sees it.
template <typename S, typename V>
static _FORCE_INLINE_ bool _access_array(ECSOp p_op, void *r_dst, const int64_t *p_index, const void *p_value, const uint8_t *p_mask, uint8_t *p_data, int64_t p_size, int p_stride, int p_from, int p_to) {
	S *data = (S *)p_data;
	const V *value = (const V *)p_value;
	V *d = (V *)r_dst;
	bool valid = true;
	for (int i = p_from; i < p_to; i++) {
		if (p_mask && !p_mask[i]) {
			if (d) {
				d[i] = V();
			}
			continue;
		}
		int64_t index = p_index[i];
		index = index < 0 ? index + p_size : index; // As in scripts, -1 is the last one.
		if (unlikely((uint64_t)index >= (uint64_t)p_size)) {
			valid = false;
			if (d) {
				d[i] = V();
			}
			continue;
		}
		S &element = data[index * p_stride];
		switch (p_op) {
			case ECSOp::LOAD_ARRAY:
				d[i] = (V)element;
				break;
			case ECSOp::STORE_ARRAY:
				element = (S)value[i];
				break;
			default:
				element = (S)((V)element + value[i]);
				break;
		}
	}
	return valid;
}

void ECSProgram::_execute(const ECSInstruction &p_in, int p_from, int p_to) {
	void *const *s = pointers.ptr();
	void *d = p_in.dst >= 0 ? s[p_in.dst] : nullptr;
	const void *a = p_in.a >= 0 ? s[p_in.a] : nullptr;
	const void *b = p_in.b >= 0 ? s[p_in.b] : nullptr;
	const void *c = p_in.c >= 0 ? s[p_in.c] : nullptr;
	const uint8_t *mask = p_in.mask >= 0 ? (const uint8_t *)s[p_in.mask] : nullptr;
	const int from = p_from;
	const int to = p_to;

	switch (p_in.op) {
		case ECSOp::MOVE:
			switch (get_value_size(slots[p_in.dst].type)) {
				case 1:
					_move<uint8_t>(d, a, mask, from, to);
					break;
				case 4:
					_move<uint32_t>(d, a, mask, from, to);
					break;
				default:
					_move<uint64_t>(d, a, mask, from, to);
					break;
			}
			break;
		case ECSOp::SELECT:
			switch (get_value_size(slots[p_in.dst].type)) {
				case 1:
					_select<uint8_t>(d, a, b, (const uint8_t *)c, from, to);
					break;
				case 4:
					_select<uint32_t>(d, a, b, (const uint8_t *)c, from, to);
					break;
				default:
					_select<uint64_t>(d, a, b, (const uint8_t *)c, from, to);
					break;
			}
			break;

#define MAP(m_op, m_to, m_from, m_expression)                                                  \
	case ECSOp::m_op:                                                                          \
		_map<m_to, m_from>(d, a, from, to, [](m_from x) -> m_to { return (m_to)(m_expression); }); \
		break;
#define MAP2(m_op, m_to, m_from, m_expression)                                                              \
	case ECSOp::m_op:                                                                                       \
		_map2<m_to, m_from>(d, a, b, from, to, [](m_from x, m_from y) -> m_to { return (m_to)(m_expression); }); \
		break;

			MAP2(ADD_REAL, float, float, x + y)
			MAP2(SUB_REAL, float, float, x - y)
			MAP2(MUL_REAL, float, float, x * y)
			MAP2(DIV_REAL, float, float, x / y)
			MAP(SQRT_REAL, float, float, Math::sqrt(x))
			MAP(NEG_REAL, float, float, -x)
			MAP2(ADD_FLOAT, double, double, x + y)
			MAP2(SUB_FLOAT, double, double, x - y)
			MAP2(MUL_FLOAT, double, double, x * y)
			MAP2(DIV_FLOAT, double, double, x / y)
			MAP(NEG_FLOAT, double, double, -x)
			MAP(ABS_FLOAT, double, double, Math::abs(x))
			MAP2(MIN_FLOAT, double, double, x < y ? x : y)
			MAP2(MAX_FLOAT, double, double, x > y ? x : y)
			MAP(SQRT_FLOAT, double, double, Math::sqrt(x))
			MAP(SIN_FLOAT, double, double, Math::sin(x))
			MAP(COS_FLOAT, double, double, Math::cos(x))
			MAP2(ATAN2_FLOAT, double, double, Math::atan2(x, y))
			MAP2(ADD_INT, int64_t, int64_t, x + y)
			MAP2(SUB_INT, int64_t, int64_t, x - y)
			MAP2(MUL_INT, int64_t, int64_t, x * y)
			MAP(NEG_INT, int64_t, int64_t, -x)
			MAP2(MIN_INT, int64_t, int64_t, x < y ? x : y)
			MAP2(MAX_INT, int64_t, int64_t, x > y ? x : y)
			MAP(REAL_TO_FLOAT, double, float, x)
			MAP(FLOAT_TO_REAL, float, double, x)
			MAP(INT_TO_FLOAT, double, int64_t, x)
			MAP(INT_TO_REAL, float, int64_t, x)
			// Lanes outside of the mask may hold anything, and C++ does not define
			// this conversion for values that do not fit.
			MAP(FLOAT_TO_INT, int64_t, double, x >= -9223372036854775808.0 && x < 9223372036854775808.0 ? (int64_t)x : INT64_MIN)
			MAP2(EQ_REAL, uint8_t, float, x == y)
			MAP2(NE_REAL, uint8_t, float, x != y)
			MAP2(EQ_FLOAT, uint8_t, double, x == y)
			MAP2(NE_FLOAT, uint8_t, double, x != y)
			MAP2(LT_FLOAT, uint8_t, double, x < y)
			MAP2(LE_FLOAT, uint8_t, double, x <= y)
			MAP2(EQ_INT, uint8_t, int64_t, x == y)
			MAP2(NE_INT, uint8_t, int64_t, x != y)
			MAP2(LT_INT, uint8_t, int64_t, x < y)
			MAP2(LE_INT, uint8_t, int64_t, x <= y)
			MAP2(AND, uint8_t, uint8_t, x & y)
			MAP2(OR, uint8_t, uint8_t, x | y)
			MAP(NOT, uint8_t, uint8_t, x ^ 1)
			MAP2(AND_NOT, uint8_t, uint8_t, x & (y ^ 1))
#undef MAP
#undef MAP2

		case ECSOp::CLAMP_FLOAT:
			_clamp<double>(d, a, b, c, from, to);
			break;
		case ECSOp::CLAMP_INT:
			_clamp<int64_t>(d, a, b, c, from, to);
			break;

		case ECSOp::LOAD_ARRAY:
		case ECSOp::STORE_ARRAY:
		case ECSOp::ADD_TO_ARRAY: {
			const ECSArray &array = arrays[p_in.target];
			const int64_t *index = (const int64_t *)a;
			const int component = p_in.component;
			bool valid = true;
			switch (array.type) {
				case Variant::PACKED_INT32_ARRAY:
					valid = _access_array<int32_t, int64_t>(p_in.op, d, index, b, mask, array.data, array.size, 1, from, to);
					break;
				case Variant::PACKED_FLOAT32_ARRAY:
					valid = _access_array<float, double>(p_in.op, d, index, b, mask, array.data, array.size, 1, from, to);
					break;
				case Variant::PACKED_VECTOR2_ARRAY:
					valid = _access_array<float, float>(p_in.op, d, index, b, mask, array.data + component * 4, array.size, 2, from, to);
					break;
				case Variant::PACKED_VECTOR3_ARRAY:
					valid = _access_array<float, float>(p_in.op, d, index, b, mask, array.data + component * 4, array.size, 3, from, to);
					break;
				default:
					break;
			}
			if (unlikely(!valid)) {
				abandoned = true;
				abandoned_reason = vformat("line %d uses an index outside of an array", p_in.line);
			}
		} break;

		case ECSOp::LOAD_CELL: {
			const ECSCell &cell = cells[p_in.target];
			for (int i = from; i < to; i++) {
				switch (cell.type) {
					case ECSValueType::BOOL:
						((uint8_t *)d)[i] = cell.as_bool;
						break;
					case ECSValueType::INT:
						((int64_t *)d)[i] = cell.as_int;
						break;
					case ECSValueType::FLOAT:
						((double *)d)[i] = cell.as_float;
						break;
					case ECSValueType::REAL:
						((float *)d)[i] = cell.as_real;
						break;
				}
			}
		} break;
		case ECSOp::STORE_CELL: {
			ECSCell &cell = cells[p_in.target];
			for (int i = from; i < to; i++) {
				if (mask && !mask[i]) {
					continue;
				}
				switch (cell.type) {
					case ECSValueType::BOOL:
						cell.as_bool = ((const uint8_t *)a)[i];
						break;
					case ECSValueType::INT:
						cell.as_int = ((const int64_t *)a)[i];
						break;
					case ECSValueType::FLOAT:
						cell.as_float = ((const double *)a)[i];
						break;
					case ECSValueType::REAL:
						cell.as_real = ((const float *)a)[i];
						break;
				}
			}
		} break;
		case ECSOp::STORE_CELL_OBJECT: {
			ECSCell &cell = cells[p_in.target];
			for (int i = from; i < to; i++) {
				if (!mask || mask[i]) {
					cell.as_int = first_row + i;
				}
			}
		} break;
		case ECSOp::KEEP_SMALLEST:
		case ECSOp::KEEP_LARGEST: {
			const double *values = (const double *)a;
			const bool largest = p_in.op == ECSOp::KEEP_LARGEST;
			double best = cells[p_in.target].as_float;
			int best_lane = -1;
			for (int i = from; i < to; i++) {
				if (mask && !mask[i]) {
					continue;
				}
				const double value = values[i];
				if ((largest ? value > best : value < best) || (p_in.or_equal && value == best)) {
					best = value;
					best_lane = i;
				}
			}
			if (best_lane < 0) {
				break;
			}
			cells[p_in.target].as_float = best;
			for (int i = 0; i < 2; i++) {
				if (p_in.extra_cell[i] < 0) {
					continue;
				}
				ECSInstruction store;
				store.op = p_in.extra_value[i] < 0 ? ECSOp::STORE_CELL_OBJECT : ECSOp::STORE_CELL;
				store.a = p_in.extra_value[i];
				store.target = p_in.extra_cell[i];
				_execute(store, best_lane, best_lane + 1);
			}
		} break;
		case ECSOp::ABANDON:
			if (_is_any_set(p_in.a, from, to)) {
				abandoned = true;
				abandoned_reason = reasons[p_in.target];
			}
			break;
		case ECSOp::LOAD_SIZE:
			for (int i = from; i < to; i++) {
				((int64_t *)d)[i] = arrays[p_in.target].size;
			}
			break;
		case ECSOp::SKIP_IF_NONE:
		case ECSOp::REPEAT_IF_ANY:
			break; // Handled by the loops below.
	}
}

void ECSProgram::_execute_range(int p_begin, int p_end, int p_from, int p_to) {
	int i = p_begin;
	while (i < p_end) {
		const ECSInstruction &in = code[i];
		if (in.op == ECSOp::SKIP_IF_NONE) {
			i = _is_any_set(in.a, p_from, p_to) ? i + 1 : in.target;
			continue;
		}
		if (in.op == ECSOp::REPEAT_IF_ANY) {
			// An abandoned step has wrong values, so the loop might never end.
			i = !abandoned && _is_any_set(in.a, p_from, p_to) ? in.target : i + 1;
			continue;
		}
		_execute(in, p_from, p_to);
		i++;
	}
}

bool ECSProgram::can_abandon() const {
	return !reasons.is_empty() || !arrays.is_empty();
}

bool ECSProgram::run(LocalVector<ECSColumn> &p_columns, int p_rows) {
	for (const ECSInstruction &in : prologue) {
		_execute(in, 0, BLOCK);
	}
	const int count = code.size();
	for (int row = 0; row < p_rows; row += BLOCK) {
		first_row = row;
		const int lanes = MIN(BLOCK, p_rows - row);
		for (uint32_t i = 0; i < slots.size(); i++) {
			if (slots[i].kind == ECSSlot::COLUMN) {
				ECSColumn &column = p_columns[slots[i].column];
				pointers[i] = column.data.ptr() + (size_t)row * get_value_size(column.type);
			}
		}
		int i = 0;
		while (i < count) {
			if (ordered_end[i] > 0) {
				for (int lane = 0; lane < lanes; lane++) {
					_execute_range(i, ordered_end[i], lane, lane + 1);
				}
				i = ordered_end[i];
				continue;
			}
			const ECSInstruction &in = code[i];
			if (in.op == ECSOp::SKIP_IF_NONE) {
				i = _is_any_set(in.a, 0, lanes) ? i + 1 : in.target;
				continue;
			}
			if (in.op == ECSOp::REPEAT_IF_ANY) {
				i = !abandoned && _is_any_set(in.a, 0, lanes) ? in.target : i + 1;
				continue;
			}
			_execute(in, 0, lanes);
			i++;
		}
		if (unlikely(abandoned)) {
			for (ECSArray &array : arrays) {
				if (!array.backup.is_empty()) {
					memcpy(array.data, array.backup.ptr(), array.backup.size());
				}
			}
			return false;
		}
	}
	return true;
}

/* Shared objects */

static bool _read_shared(const ECSSharedValue &p_value, Variant &r_value, String &r_error) {
	Object *object = ObjectDB::get_instance(p_value.object);
	if (!object) {
		r_error = vformat("The object that holds '%s' no longer exists.", p_value.name);
		return false;
	}
	if (p_value.member >= 0) {
		const Variant *member = ECSProgram::find_same_member(object, p_value.name, p_value.member);
		if (!member) {
			r_error = vformat("The script that holds '%s' has changed.", p_value.name);
			return false;
		}
		r_value = *member;
	} else if (!ECSProgram::get_engine_property(object, p_value.name, r_value)) {
		r_error = vformat("A script now answers for '%s'.", p_value.name);
		return false;
	}
	if (!p_value.is_object && r_value.get_type() != p_value.type) {
		r_error = vformat("'%s' changed its type.", p_value.name);
		return false;
	}
	return true;
}

static void _split(const Variant &p_value, double *r_floats, int64_t &r_int) {
	switch (p_value.get_type()) {
		case Variant::BOOL:
			r_int = (bool)p_value;
			break;
		case Variant::INT:
			r_int = p_value;
			break;
		case Variant::FLOAT:
			r_floats[0] = p_value;
			break;
		case Variant::VECTOR2: {
			const Vector2 v = p_value;
			r_floats[0] = v.x;
			r_floats[1] = v.y;
		} break;
		case Variant::VECTOR3: {
			const Vector3 v = p_value;
			r_floats[0] = v.x;
			r_floats[1] = v.y;
			r_floats[2] = v.z;
		} break;
		default:
			break;
	}
}

bool ECSProgram::begin_step(double p_delta, String &r_error) {
	abandoned = false;
	if (delta_slot >= 0) {
		_fill(delta_slot, p_delta, 0);
	}
	Variant value;
	for (const ECSUniform &uniform : uniforms) {
		if (!_read_shared(uniform, value, r_error)) {
			return false;
		}
		double floats[3] = {};
		int64_t integer = 0;
		_split(value, floats, integer);
		for (int i = 0; i < get_component_count(uniform.type); i++) {
			_fill(uniform.slots[i], floats[i], integer);
		}
	}
	for (ECSCell &cell : cells) {
		if (!_read_shared(shared_cells[cell.shared], value, r_error)) {
			return false;
		}
		if (cell.is_object) {
			cell.as_int = -1;
			continue;
		}
		double floats[3] = {};
		int64_t integer = 0;
		_split(value, floats, integer);
		switch (cell.type) {
			case ECSValueType::BOOL:
				cell.as_bool = integer != 0;
				break;
			case ECSValueType::INT:
				cell.as_int = integer;
				break;
			case ECSValueType::FLOAT:
				cell.as_float = floats[0];
				break;
			case ECSValueType::REAL:
				cell.as_real = (float)floats[cell.component];
				break;
		}
	}
	for (ECSArray &array : arrays) {
		if (!_read_shared(array, value, r_error)) {
			return false;
		}
		// Script arrays are shared by reference, so this is the array itself.
#define ARRAY(m_type, m_getter)                                                                                   \
	case Variant::m_type: {                                                                                       \
		auto *packed = VariantInternal::m_getter(&value);                                                         \
		array.identity = packed;                                                                                  \
		array.size = packed->size();                                                                              \
		array.data = array.written ? (uint8_t *)packed->ptrw() : (uint8_t *)const_cast<void *>((const void *)packed->ptr()); \
	} break;
		switch (array.type) {
			ARRAY(PACKED_INT32_ARRAY, get_int32_array)
			ARRAY(PACKED_FLOAT32_ARRAY, get_float32_array)
			ARRAY(PACKED_VECTOR2_ARRAY, get_vector2_array)
			ARRAY(PACKED_VECTOR3_ARRAY, get_vector3_array)
			default:
				break;
		}
#undef ARRAY
	}
	for (uint32_t i = 0; i < arrays.size(); i++) {
		for (uint32_t j = 0; j < i; j++) {
			if (arrays[i].identity == arrays[j].identity && (arrays[i].written || arrays[j].written)) {
				r_error = vformat("'%s' and '%s' are the same array.", arrays[j].name, arrays[i].name);
				return false;
			}
		}
		ECSArray &array = arrays[i];
		if (array.written && can_abandon()) {
			const int element = array.type == Variant::PACKED_VECTOR2_ARRAY ? 8 : (array.type == Variant::PACKED_VECTOR3_ARRAY ? 12 : 4);
			array.backup.resize(array.size * element);
			if (array.size > 0) {
				memcpy(array.backup.ptr(), array.data, array.backup.size());
			}
		}
	}
	return true;
}

bool ECSProgram::end_step(const LocalVector<Object *> &p_objects, String &r_error) {
	for (const ECSCell &cell : cells) {
		if (!cell.written) {
			continue;
		}
		const ECSSharedValue &shared = shared_cells[cell.shared];
		Object *object = ObjectDB::get_instance(shared.object);
		if (!object) {
			r_error = vformat("The object that holds '%s' no longer exists.", shared.name);
			return false;
		}
		Variant *member = get_member(object, shared.member);
		if (cell.is_object) {
			if (cell.as_int >= 0) {
				*member = p_objects[cell.as_int];
			}
			continue;
		}
		switch (shared.type) {
			case Variant::BOOL:
				*member = cell.as_bool;
				break;
			case Variant::INT:
				*member = cell.as_int;
				break;
			case Variant::FLOAT:
				*member = cell.as_float;
				break;
			case Variant::VECTOR2:
				(*VariantInternal::get_vector2(member))[cell.component] = cell.as_real;
				break;
			case Variant::VECTOR3:
				(*VariantInternal::get_vector3(member))[cell.component] = cell.as_real;
				break;
			default:
				break;
		}
	}
	return true;
}
