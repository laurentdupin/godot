/**************************************************************************/
/*  ecs_scene.cpp                                                         */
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

#include "ecs_scene.h"

#include "ecs_batch_rules.h"

#include "core/config/engine.h"
#include "core/debugger/engine_debugger.h"
#include "core/object/class_db.h"
#include "core/os/os.h"

// Looks for nodes that can now be in a batch, although nothing told so.
static constexpr int FRAMES_BETWEEN_LOOKS = 120;

String ECSScene::_get_failure_key(const Key &p_key) {
	return itos(p_key.script->get_instance_id()) + ":" + itos(p_key.parent);
}

String ECSScene::_get_parent_path(const Key &p_key) const {
	const Node *parent = ObjectDB::get_instance<Node>(p_key.parent);
	return parent && parent->is_inside_tree() ? String(get_path_to(parent)) : String();
}

// A scene inside of this one takes care of its own nodes.
bool ECSScene::_is_mine(const Node *p_node) const {
	for (const Node *node = p_node->get_parent(); node; node = node->get_parent()) {
		if (const ECSScene *scene = Object::cast_to<ECSScene>(node)) {
			return scene == this;
		}
	}
	return false;
}

bool ECSScene::_owns(const Node *p_node) const {
	if (!p_node->get_process_batch()) {
		return false;
	}
	for (const Group &group : groups) {
		if (group.batch->has(p_node)) {
			return true;
		}
	}
	return false;
}

void ECSScene::_add_failure(const Key &p_key, const String &p_reason, bool p_ran_well) {
	Failure &failure = failures[_get_failure_key(p_key)];
	failure.wait = p_ran_well ? 1 : failure.wait * 2;
	failure.next_try = frame + failure.wait;
	failure.reason = p_reason;
}

void ECSScene::_add_normal(const Key &p_key, int p_count, const String &p_reason) {
	const String script = p_key.script.is_valid() ? p_key.script->get_path() : String();
	const String parent = _get_parent_path(p_key);
	for (Normal &other : normal) {
		if (other.script == script && other.parent == parent && other.reason == p_reason) {
			other.count += p_count;
			return;
		}
	}
	normal.push_back({ script, parent, p_reason, p_count });
}

void ECSScene::_before_process(const Vector<Node *> &p_nodes) {
	if (!batching) {
		if (EngineDebugger::is_active()) {
			_send_status();
		}
		return;
	}
	frame++;
	bool look = nodes_version != get_tree()->get_process_nodes_version() || frame >= next_look;
	for (const Group &group : groups) {
		look = look || group.batch->needs_update();
	}
	if (look) {
		_regroup(p_nodes);
	}
#ifdef DEBUG_ENABLED
	for (const Group &group : groups) {
		group.batch->check_some();
	}
#endif
	if (EngineDebugger::is_active()) {
		_send_status();
	}
}

void ECSScene::_before_threads() {
	for (const Group &group : groups) {
		group.batch->hand_over_to_threads();
	}
}

// Those that stay in the main group can be in a batch again after the next look.
void ECSScene::_thread_group_changes(const Node *p_node) {
	for (const Group &group : groups) {
		group.batch->leave_with(p_node);
	}
	refused.clear(); // It may have been the reason.
	nodes_version = UINT64_MAX;
}

// Takes out the nodes that cannot be in a batch. This looks at everything below a
// node, so it is only done where there are enough neighbours.
void ECSScene::_split_runs(LocalVector<Run> &r_runs) {
	for (HashMap<ObjectID, Refusal>::Iterator E = refused.begin(); E;) {
		HashMap<ObjectID, Refusal>::Iterator next = E;
		++next;
		if (frame >= E->value.until) {
			refused.remove(E);
		}
		E = next;
	}

	LocalVector<Run> result;
	for (Run &run : r_runs) {
		bool check = false;
		if (!run.is_same) {
			const Failure *failure = failures.getptr(_get_failure_key(run.key));
			check = (int)run.nodes.size() >= minimum && !(failure && frame < failure->next_try);
			for (uint32_t i = 0; i < run.nodes.size() && !check; i++) {
				check = _owns(run.nodes[i]);
			}
		}
		if (!check) {
			result.push_back(run);
			continue;
		}
		Run part;
		part.key = run.key;
		part.asleep = run.asleep;
		for (Node3D *node : run.nodes) {
			// One of its own may have started internal processing, which nothing else tells.
			if (!_owns(node) || node->is_processing_internal()) {
				const Refusal *known = refused.getptr(node->get_instance_id());
				Refusal refusal;
				if (known) {
					refusal = *known;
				} else {
					refusal.reason = ECSBatchRules::check_object(node);
					refusal.until = frame + FRAMES_BETWEEN_LOOKS;
				}
				if (!refusal.reason.is_empty()) {
					if (!known) {
						refused[node->get_instance_id()] = refusal;
					}
					_add_normal(run.key, 1, refusal.reason);
					next_look = MIN(next_look, refusal.until);
					if (!part.nodes.is_empty()) {
						result.push_back(part);
						part.nodes.clear();
					}
					continue;
				}
			}
			part.nodes.push_back(node);
		}
		if (!part.nodes.is_empty()) {
			result.push_back(part);
		}
	}
	r_runs = std::move(result);
}

void ECSScene::_regroup(const Vector<Node *> &p_nodes) {
	nodes_version = get_tree()->get_process_nodes_version();
	next_look = UINT64_MAX;
	looks++;
	normal.clear();

	for (Group &group : groups) {
		group.claimed = false;
		if (!group.batch->is_active()) {
			_add_failure(group.key, group.batch->get_failure(), group.batch->get_steps() > 600);
		}
	}

	// Find the neighbours that can share a batch.
	LocalVector<Run> runs;
	bool open = false; // Whether the next node can still join the last run.
	const Node *last_parent = nullptr;
	bool last_is_mine = false;
	for (int64_t index = 0; index < p_nodes.size(); index++) {
		Node *node = p_nodes[index];
		if (get_tree()->was_removed_in_this_pass(node)) {
			nodes_version = UINT64_MAX; // Only in this pass, so look again in the next one.
			continue;
		}
		if (node->get_parent() != last_parent) {
			last_parent = node->get_parent();
			last_is_mine = _is_mine(node);
		}
		if (!last_is_mine) {
			open = false;
			continue;
		}
		if (node->get_process_batch() && node->is_processing() && node->can_process()) {
			// Usually nothing changed, and there may be thousands of nodes.
			int same = -1;
			for (uint32_t i = 0; i < groups.size() && same < 0; i++) {
				if (groups[i].batch->has(node) && groups[i].batch->is_same(p_nodes.ptr() + index, p_nodes.size() - index)) {
					same = i;
				}
			}
			if (same >= 0) {
				const Key &same_key = groups[same].key;
				if (!open || !(runs[runs.size() - 1].key == same_key)) {
					Run run;
					run.key = same_key;
					run.group = same;
					run.is_same = true;
					runs.push_back(run);
					open = true;
				}
				Run &run = runs[runs.size() - 1];
				const int count = groups[same].batch->get_count();
				run.is_same = run.is_same && run.nodes.is_empty();
				for (int i = 0; i < count; i++) {
					run.nodes.push_back(static_cast<Node3D *>(p_nodes[index + i]));
				}
				index += count - 1;
				continue;
			}
		}
		Key key;
		key.parent = last_parent->get_instance_id();
		key.script = node->get_script();
		key.priority = node->get_process_priority();
		key.process_mode = node->get_process_mode();
		Node3D *object = Object::cast_to<Node3D>(node);
		if (object) {
			key.rotation_order = (int)object->get_rotation_order();
		}
		if (!node->is_processing() || !node->can_process()) {
			open = open && !node->is_processing_internal();
			if (open) {
				runs[runs.size() - 1].asleep.push_back(node->get_instance_id());
			}
			continue;
		}
		if (object && object->is_moved_by_parent_batch()) {
			object->leave_parent_batch(); // It started to process, so it now moves by itself.
		}
		if (!object || key.script.is_null()) {
			_add_normal(key, 1, object ? "Only nodes with a CGD or GDScript script can be in a batch." : "Only Node3D and what builds on it can be in a batch.");
			open = false;
			continue;
		}
		if (!open || !(runs[runs.size() - 1].key == key)) {
			Run run;
			run.key = key;
			runs.push_back(run);
			open = true;
		}
		Run &run = runs[runs.size() - 1];
		run.nodes.push_back(object);
		run.is_same = false;
	}
	_split_runs(runs);
	for (Run &run : runs) {
		if (run.is_same) {
			groups[run.group].claimed = true;
		} else {
			run.group = -1;
		}
	}

	// Which batch goes on with which nodes.
	for (Run &run : runs) {
		for (uint32_t i = 0; i < groups.size() && run.group < 0; i++) {
			Group &group = groups[i];
			// Half of the minimum, so that a batch does not start and stop all the time.
			if (group.claimed || !group.batch->is_active() || !(group.key == run.key) || (int)run.nodes.size() < MAX(1, minimum / 2)) {
				continue;
			}
			for (const Node3D *node : run.nodes) {
				if (group.batch->has(node)) {
					run.group = i;
					group.claimed = true;
					break;
				}
			}
		}
	}
	for (Group &group : groups) {
		if (!group.claimed) {
			group.batch->release();
		}
	}
	for (const Run &run : runs) {
		if (run.is_same) {
			continue;
		}
		for (Node3D *node : run.nodes) {
			if (node->get_process_batch() && (run.group < 0 || !groups[run.group].batch->has(node))) {
				for (Group &group : groups) {
					if (group.batch->has(node)) {
						group.batch->leave(node);
					}
				}
			}
		}
	}

	HashMap<String, int> amounts; // Of nodes with the same script, in all runs.
	for (const Run &run : runs) {
		amounts[_get_failure_key(run.key)] += run.nodes.size();
	}
	for (Run &run : runs) {
		if (run.is_same) {
			groups[run.group].batch->set_asleep(run.asleep);
			continue;
		}
		const String failure_key = _get_failure_key(run.key);
		if (run.group >= 0) {
			ECSScriptBatch &batch = **groups[run.group].batch;
			batch.set_asleep(run.asleep);
			if (!batch.update(run.nodes)) {
				_add_failure(run.key, batch.get_failure(), batch.get_steps() > 600);
				groups[run.group].claimed = false;
				_add_normal(run.key, run.nodes.size(), batch.get_failure());
				next_look = MIN(next_look, failures[failure_key].next_try);
			}
			continue;
		}
		if ((int)run.nodes.size() < minimum) {
			const bool split = amounts[failure_key] >= minimum;
			_add_normal(run.key, run.nodes.size(), split ? String("Other nodes run in between them.") : vformat("Fewer than %d neighbours with this script.", minimum));
			continue;
		}
		const Failure *failure = failures.getptr(failure_key);
		if (failure && frame < failure->next_try) {
			_add_normal(run.key, run.nodes.size(), failure->reason);
			next_look = MIN(next_look, failure->next_try);
			continue;
		}
		Group group;
		group.key = run.key;
		group.claimed = true;
		group.batch.instantiate();
		group.batch->set_merge_smallest(merge);
		if (group.batch->start(run.nodes)) {
			group.batch->set_asleep(run.asleep);
			groups.push_back(group);
		} else {
			_add_failure(run.key, group.batch->get_failure(), false);
			_add_normal(run.key, run.nodes.size(), group.batch->get_failure());
			next_look = MIN(next_look, failures[failure_key].next_try);
		}
	}
	for (int i = (int)groups.size() - 1; i >= 0; i--) {
		if (!groups[i].claimed) {
			groups.remove_at(i);
		}
	}
}

void ECSScene::_release_all() {
	for (Group &group : groups) {
		group.batch->release();
	}
	groups.clear();
	normal.clear();
	failures.clear();
	refused.clear();
	nodes_version = UINT64_MAX;
}

void ECSScene::set_batching(bool p_enabled) {
	batching = p_enabled;
	if (!batching) {
		_release_all();
	}
}

void ECSScene::set_minimum_batch_size(int p_size) {
	minimum = MAX(1, p_size);
	nodes_version = UINT64_MAX;
}

void ECSScene::set_merge_smallest(bool p_enabled) {
	merge = p_enabled;
	_release_all();
}

void ECSScene::step(double p_delta) {
	ERR_FAIL_COND(!is_inside_tree());
	const Vector<Node *> &nodes = get_tree()->get_process_nodes();
	if (batching) {
		_before_process(nodes);
	}
	LocalVector<ObjectID> ids;
	for (const Node *node : nodes) {
		if (_is_mine(node)) {
			ids.push_back(node->get_instance_id());
		}
	}
	for (Group &group : groups) {
		group.batch->set_test_delta(p_delta);
	}
	static uint64_t pass = UINT64_MAX / 2; // Never one of the real ones.
	pass++;
	const Variant delta = p_delta;
	const Variant *arguments[1] = { &delta };
	for (const ObjectID &id : ids) {
		Node *node = ObjectDB::get_instance<Node>(id);
		if (!node || !node->is_inside_tree() || !node->is_processing() || !node->can_process()) {
			continue;
		}
		uint32_t count = 0;
		Node *last = nullptr;
		if (!node->get_process_batch() || !node->get_process_batch()->process_node(node, pass, count, last)) {
			Callable::CallError call_error;
			node->callp(SNAME("_process"), arguments, 1, call_error);
		}
	}
	for (Group &group : groups) {
		group.batch->set_test_delta(-1.0);
	}
}

void ECSScene::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
			if (!Engine::get_singleton()->is_editor_hint()) {
				get_tree()->add_process_batcher(&batcher);
				in_tree = true;
			}
			break;
		case NOTIFICATION_EXIT_TREE:
			_release_all();
			if (in_tree) {
				get_tree()->remove_process_batcher(&batcher);
				in_tree = false;
			}
			break;
	}
}

/* Reporting */

TypedArray<Dictionary> ECSScene::get_status() const {
	TypedArray<Dictionary> result;
	for (const Group &group : groups) {
		Dictionary entry;
		entry["script"] = group.key.script->get_path();
		entry["parent"] = _get_parent_path(group.key);
		entry["count"] = group.batch->get_count();
		entry["batch"] = group.batch->is_active();
		entry["reason"] = group.batch->get_failure();
		if (!group.batch->is_active()) {
			result.push_back(entry); // It just stopped.
			continue;
		}
		entry["timings"] = group.batch->get_timings();
		entry["report"] = group.batch->get_report();
		result.push_back(entry);
	}
	for (const Normal &other : normal) {
		Dictionary entry;
		entry["script"] = other.script;
		entry["parent"] = other.parent;
		entry["count"] = other.count;
		entry["batch"] = false;
		entry["reason"] = other.reason;
		result.push_back(entry);
	}
	return result;
}

void ECSScene::_send_status() {
	const uint64_t now = OS::get_singleton()->get_ticks_msec();
	if (now < next_message) {
		return;
	}
	next_message = now + 500;
	if (!batching) {
		normal.clear();
		Key key;
		int count = 0;
		for (const Node *node : get_tree()->get_process_nodes()) {
			if (!node->is_processing() || !_is_mine(node)) {
				continue;
			}
			const Ref<Script> script = node->get_script();
			const ObjectID parent = node->get_parent()->get_instance_id();
			if (count > 0 && (key.parent != parent || key.script != script)) {
				_add_normal(key, count, "Batching is switched off for this scene.");
				count = 0;
			}
			key.parent = parent;
			key.script = script;
			count++;
		}
		if (count > 0) {
			_add_normal(key, count, "Batching is switched off for this scene.");
		}
	}
	Array message;
	message.push_back(String(get_path()));
	message.push_back(get_status());
	EngineDebugger::get_singleton()->send_message("ecs:status", message);
}

void ECSScene::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_batching", "enabled"), &ECSScene::set_batching);
	ClassDB::bind_method(D_METHOD("is_batching"), &ECSScene::is_batching);
	ClassDB::bind_method(D_METHOD("set_minimum_batch_size", "size"), &ECSScene::set_minimum_batch_size);
	ClassDB::bind_method(D_METHOD("get_minimum_batch_size"), &ECSScene::get_minimum_batch_size);
	ClassDB::bind_method(D_METHOD("get_status"), &ECSScene::get_status);
	ClassDB::bind_method(D_METHOD("get_look_count"), &ECSScene::get_look_count);
	ClassDB::bind_method(D_METHOD("step", "delta"), &ECSScene::step);
	ClassDB::bind_method(D_METHOD("set_merge_smallest", "enabled"), &ECSScene::set_merge_smallest);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "batching"), "set_batching", "is_batching");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "minimum_batch_size", PROPERTY_HINT_RANGE, "1,1000,1,or_greater"), "set_minimum_batch_size", "get_minimum_batch_size");
}

ECSScene::~ECSScene() {
	_release_all();
}
