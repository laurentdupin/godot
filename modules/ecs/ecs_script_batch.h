/**************************************************************************/
/*  ecs_script_batch.h                                                    */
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

#include "ecs_batch_compiler.h"
#include "ecs_batch_drawing.h"
#include "ecs_batch_rules.h"

#include "core/object/ref_counted.h"
#include "scene/3d/node_3d.h"

// Runs `_process()` of many nodes that share one script as a single batch, and
// draws their meshes together. The scripts do not change, and the result is the
// same as running them one by one. When the batch meets something it cannot do,
// it undoes the step, and the nodes run normally in that step.
//
// The columns hold the only current values. The first time that anything else
// uses an object, that object gets its values back, until the next step.
// `ECSScene` makes and updates these batches by itself.
// See modules/ecs/ECS_SCENES_PLAN.md.
class ECSScriptBatch : public RefCounted {
	GDCLASS(ECSScriptBatch, RefCounted);

	// Not second base classes: MSVC then makes method pointers with undefined
	// bytes in them, and comparing Callables no longer works.
	struct Values : public ExternalValues {
		ECSScriptBatch *batch = nullptr;
		virtual void hand_over(int p_id) override { batch->_hand_over(p_id); }
		virtual void changed(int p_id) override { batch->_changed(p_id); }
	};
	struct Turn : public NodeProcessBatch {
		ECSScriptBatch *batch = nullptr;
		virtual bool process_node(Node *p_node, uint64_t p_pass, uint32_t &r_count, Node *&r_last) override { return batch->_process_node(p_node, p_pass, r_count, r_last); }
		virtual void node_changed() override { batch->touched = true; }
	};
	Values values;
	Turn turn;

	struct Row {
		Node3D *node = nullptr; // Null when the object left. The row goes away before the next step.
		int id = -1; // Stays the same when rows move.
		Vector3 scale = Vector3(1, 1, 1);
		bool handed_over = false; // The current values are in the object, not in the columns.
		bool changed = false; // What is below the object must be looked at again.
		LocalVector<Node3D *> followers; // Every Node3D below the object.
		LocalVector<ECSDrawnPart> parts;
	};
	LocalVector<Row> rows;
	LocalVector<Object *> objects; // The nodes of `rows`.
	LocalVector<int> row_of_id;
	LocalVector<int> free_ids;
	LocalVector<int> handed_over; // The ids of those rows.
	LocalVector<ObjectID> asleep; // Nodes in between the objects that did not run when this was set.
	int left = 0; // Rows without an object.
	bool mixed = false; // An object left that still runs, somewhere in between the others.
	bool entries_changed = true;

	LocalVector<ObjectID> reference_ids; // What each of `code.self_references` refers to.
	HashSet<ObjectID> shared_ids;
	EulerOrder rotation_order = EulerOrder::YXZ;
	ECSBatchDrawing drawing;
	ECSBatchCode code;
	int position_variable = -1;
	int rotation_variable = -1;
	bool active = false;
	bool merge = true;
	double test_delta = -1.0;
	String failure;

	uint64_t last_pass = 0;
	bool ran_in_pass = false;
	bool touched = false; // Objects may have stopped processing.
	int steps = 0;
	int stopped_count = 0;

	LocalVector<LocalVector<uint8_t>> backup; // Of the columns, to undo a step.
	int redone_in_a_row = 0;
	int redone_steps = 0;
	String redone_reason;
	Transform3D parent_transform;
	int used_outside = 0;
	uint64_t flushes = 0; // See `SceneTree::get_transform_flushes()`. From the last step.
	uint32_t next_check = 0;
	uint64_t scripts_version = 0; // See `GDScript::get_recompile_count()`.
	// What thread groups cost since the last step, and between the two steps before.
	struct ThreadCost {
		int given = 0;
		uint64_t usec = 0;
	} thread_cost, last_thread_cost;
	uint64_t usec_objects = 0;
	uint64_t usec_script = 0;
	uint64_t usec_redo = 0;
	uint64_t usec_drawing = 0;
	uint64_t usec_update = 0;

	bool _compile(const LocalVector<Object *> &p_objects);
	void _arrange(const LocalVector<Node3D *> &p_nodes);
	String _attach(int p_row);
	String _look(int p_row);
	void _drop_nodes(Row &r_row);
	void _evict(int p_row, bool p_is_leaving);
	void _remove_left();
	ECSBatchRules::Listeners _get_listeners(int p_id);
	void _watch_followers(const Row &p_row, bool p_enabled);
	void _let_go();
	void _stop_with(const String &p_reason);

	void _pull(int p_row);
	void _arm(int p_row);
	void _hand_over(int p_id);
	void _changed(int p_id);
	String _take_back();
	bool _is_same_reference(const Node3D *p_node) const;
	void _object_changed(int p_id);
	void _script_below_changed(int p_id);
	void _look_at_scripts();
	void _get_new_hearers(const Row &p_row, LocalVector<Node3D *> &r_nodes) const;
	static void _drop_old_moves(const LocalVector<Node3D *> &p_nodes);
	void _object_leaves(int p_id);
	void _child_entered(Node *p_child, int p_id);

	bool _process_node(Node *p_node, uint64_t p_pass, uint32_t &r_count, Node *&r_last);
	bool _step(double p_delta);
	void _undo();
	void _before_frame();

public:
	// Starts with these nodes, in the order in which they run. They must share one
	// parent, one script and the same processing settings.
	bool start(const LocalVector<Node3D *> &p_nodes);
	// Objects may join, leave or change places. The batch may stop because of it.
	bool update(const LocalVector<Node3D *> &p_nodes);
	void set_asleep(const LocalVector<ObjectID> &p_nodes) { asleep = p_nodes; }
	void leave(Node3D *p_node); // The node still runs, but no longer in this batch.
	void leave_with(const Node *p_node); // Every object that is this node, above it or below it.
	void hand_over_all(); // All objects are up to date until the next step.
	void hand_over_to_threads(); // The same, and measures it.
	void check_some(); // Reports objects that should have left. For debug builds.
	bool has(const Node *p_node) const { return p_node->get_process_batch() == &turn; }
	bool needs_update() const { return !active || mixed || touched || left > 0; }
	// Whether nothing changed for these nodes, which start with one of its own.
	bool is_same(Node *const *p_nodes, int p_count) const;
	int get_steps() const { return steps; }

	void set_test_delta(double p_delta) { test_delta = p_delta; }

	void release();
	bool is_active() const { return active; }
	int get_count() const { return active ? (int)rows.size() - left : stopped_count; }
	String get_failure() const { return failure; }
	String get_report() const;
	Dictionary get_timings() const;
	void set_merge_smallest(bool p_enabled) { merge = p_enabled; }

	ECSScriptBatch();
	~ECSScriptBatch();
};
