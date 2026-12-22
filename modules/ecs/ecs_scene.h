/**************************************************************************/
/*  ecs_scene.h                                                           */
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

#include "ecs_script_batch.h"

#include "scene/3d/node_3d.h"
#include "scene/main/scene_tree.h"

// A scene that works like any other, but runs the scripts of equal nodes in
// batches. Nodes and scripts need no changes. What cannot run in a batch runs
// normally, and `get_status()` tells why.
class ECSScene : public Node3D {
	GDCLASS(ECSScene, Node3D);

	// Not a second base class, see ECSScriptBatch.
	struct Batcher : public NodeProcessBatcher {
		ECSScene *scene = nullptr;
		virtual void before_process(const Vector<Node *> &p_nodes) override { scene->_before_process(p_nodes); }
		virtual void before_threads() override { scene->_before_threads(); }
		virtual void thread_group_changes(const Node *p_node) override { scene->_thread_group_changes(p_node); }
	};
	Batcher batcher;

	// Neighbours in the order of processing with the same key can share a batch.
	struct Key {
		ObjectID parent; // A batch can end after its parent did.
		Ref<Script> script;
		int priority = 0;
		int process_mode = 0;
		int rotation_order = 0;
		bool operator==(const Key &p_other) const {
			return parent == p_other.parent && script == p_other.script && priority == p_other.priority && process_mode == p_other.process_mode && rotation_order == p_other.rotation_order;
		}
	};
	struct Group {
		Key key;
		Ref<ECSScriptBatch> batch;
		bool claimed = false;
	};
	struct Run {
		Key key;
		LocalVector<Node3D *> nodes;
		LocalVector<ObjectID> asleep; // Nodes in between that do not run now.
		int group = -1;
		bool is_same = false; // Exactly the nodes of that batch.
	};
	// A script that did not work in a batch. Tried again later and later.
	struct Failure {
		String reason;
		uint64_t wait = 1;
		uint64_t next_try = 0;
	};
	// A node that cannot be in a batch, and when to look at it again.
	struct Refusal {
		String reason;
		uint64_t until = 0;
	};
	// What runs normally, for the report.
	struct Normal {
		String script;
		String parent;
		String reason;
		int count = 0;
	};

	LocalVector<Group> groups;
	HashMap<String, Failure> failures;
	HashMap<ObjectID, Refusal> refused;
	LocalVector<Normal> normal;
	bool batching = true;
	bool merge = true;
	int minimum = 16;
	uint64_t frame = 0;
	uint64_t next_look = 0;
	int looks = 0;
	uint64_t nodes_version = UINT64_MAX;
	uint64_t next_message = 0;
	bool in_tree = false;

	static String _get_failure_key(const Key &p_key);
	String _get_parent_path(const Key &p_key) const;
	bool _is_mine(const Node *p_node) const;
	bool _owns(const Node *p_node) const;
	void _before_process(const Vector<Node *> &p_nodes);
	void _before_threads();
	void _thread_group_changes(const Node *p_node);
	void _split_runs(LocalVector<Run> &r_runs);
	void _regroup(const Vector<Node *> &p_nodes);
	void _add_failure(const Key &p_key, const String &p_reason, bool p_ran_well);
	void _add_normal(const Key &p_key, int p_count, const String &p_reason);
	void _release_all();
	void _send_status();

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_batching(bool p_enabled);
	bool is_batching() const { return batching; }
	void set_minimum_batch_size(int p_size);
	int get_minimum_batch_size() const { return minimum; }
	TypedArray<Dictionary> get_status() const;

	// For tests: how often it had to look at all nodes.
	int get_look_count() const { return looks; }
	// For tests: runs `_process()` of everything in this scene once.
	void step(double p_delta);
	void set_merge_smallest(bool p_enabled);

	ECSScene() { batcher.scene = this; }
	~ECSScene();
};
