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

#include "scene/3d/node_3d.h"

class GeometryInstance3D;
class Mesh;
class MeshInstance3D;

// Experimental. Runs `_process()` of many nodes that share one script as a
// single batch, and draws their meshes together. The scripts do not change, and
// the result is the same as running them one by one. When the batch meets
// something it cannot do, it undoes the step and runs that step normally.
//
// The columns hold the only current values. The first time that anything else
// uses an object, that object gets its values back, until the next step.
// See modules/ecs/ECS_SCENES_PLAN.md.
class ECSScriptBatch : public Node3D {
	GDCLASS(ECSScriptBatch, Node3D);

	// Not a second base class: MSVC then makes method pointers with undefined
	// bytes in them, and comparing Callables no longer works.
	struct Values : public ExternalValues {
		ECSScriptBatch *batch = nullptr;
		virtual void hand_over(int p_row) override { batch->_hand_over(p_row); }
		virtual void stop() override;
	};
	Values values;

	struct Drawing {
		RID instance;
		RID multimesh;
		int part = 0; // Index in the meshes of each object.
		bool offset = false; // The mesh does not sit exactly on the object.
		Transform3D local;
		StringName parameter;
		int parameter_column = -1;
		AABB aabb;
		LocalVector<GeometryInstance3D *> nodes; // One for each object.
	};
	struct Replacement {
		Ref<Mesh> mesh;
		Ref<Mesh> batch_mesh;
		StringName parameter;
	};

	LocalVector<Object *> objects;
	LocalVector<ObjectID> object_ids;
	LocalVector<Vector3> scales;
	LocalVector<bool> is_handed_over;
	LocalVector<int> handed_over; // Rows whose current values are in the object, not in the columns.
	struct Follower { // A Node3D below one of the objects.
		Node3D *node = nullptr;
		int row = 0;
	};
	LocalVector<Follower> followers;
	LocalVector<ObjectID> reference_ids; // What each of `code.self_references` refers to.
	EulerOrder rotation_order = EulerOrder::YXZ;
	int used_outside = 0;
	LocalVector<Drawing> drawings;
	LocalVector<Replacement> replacements;
	LocalVector<ECSColumn> parameters;
	ECSBatchCode code;
	int position_variable = -1;
	int rotation_variable = -1;
	bool active = false;
	bool merge = true;
	String failure;
	// Objects that go back to normal processing when the batch had to stop. They
	// wait for the next turn of the batch, so that no step is skipped or doubled.
	LocalVector<ObjectID> pending;
	LocalVector<LocalVector<uint8_t>> backup; // Of the columns, to undo a step.
	bool was_processing = false; // False when only `step()` runs the objects.
	int redone_in_a_row = 0;
	int redone_steps = 0;
	String redone_reason;
	Transform3D parent_transform;
	uint64_t usec_objects = 0;
	uint64_t usec_script = 0;
	uint64_t usec_redo = 0;
	uint64_t usec_drawing = 0;

	bool _compile();
	bool _prepare_drawing();
	void _free_drawing();
	bool _check_order();
	void _watch(bool p_enabled);
	void _object_changed();
	void _let_go();
	void _stop_with(const String &p_reason);
	void _run_pending(double p_delta);
	void _enable_pending();
	void _run_normally(const LocalVector<ObjectID> &p_ids, double p_delta);
	void _redo(double p_delta);
	void _pull(int p_row);
	void _arm(int p_row);
	String _take_back();
	void _draw_all();
	void _before_frame();
	void _hand_over(int p_row);

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_batch_mesh(const Ref<Mesh> &p_mesh, const Ref<Mesh> &p_batch_mesh, const StringName &p_parameter);
	bool take_over(const TypedArray<Node> &p_nodes);
	void release();
	void step(double p_delta);

	bool is_active() const { return active; }
	bool has_pending() const { return !pending.is_empty(); }
	int get_count() const { return active ? (int)objects.size() : 0; }
	String get_failure() const { return failure; }
	String get_report() const;
	Dictionary get_timings() const;
	void set_merge_smallest(bool p_enabled) { merge = p_enabled; }
	bool is_merge_smallest() const { return merge; }

	ECSScriptBatch() { values.batch = this; }
	~ECSScriptBatch();
};
