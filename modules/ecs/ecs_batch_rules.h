/**************************************************************************/
/*  ecs_batch_rules.h                                                     */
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
#include "core/variant/callable.h"

class Node3D;

// Every condition for being in a batch is here, with what tells a batch that it no
// longer holds. When a condition is added, something must tell about it too. In debug
// builds, a batch checks some of its objects before each step, and reports an error
// when one of them broke a condition and nothing told.
//
// Condition                                  Told by
// -----------------------------------------  ----------------------------------------------------
// Type and script of the object              `script_changed`; ECSBatchCode::has_same_scripts()
// Type and script of what is below it        `script_changed`, GDScript::get_recompile_count()
// Nothing hears about moves                  Node3D::set_notify_*(), like all of Node3D's setters
// Not top level, scaling not disabled        Node3D's setters
// No physics interpolation                   Node3D::_physics_interpolated_changed()
// No skewing, the same rotation order        Node3D's setters
// Not in a thread group of its own           NodeProcessBatcher::thread_group_changes()
// Processing, but not internally             NodeProcessBatch::node_changed()
// Nothing below it is processing             ECSScene::_regroup()
// In the tree, with the same nodes below it  `tree_exiting`, `child_entered_tree`
// How it is drawn                            VisualInstance3D::_drawing_changed(), `visibility_changed`
// Not removed earlier in the same pass       SceneTree::was_removed_in_this_pass()
//
// Node3D's setters call `ExternalValues::changed()`. An object that already got its
// values back no longer does, so its settings are checked before it is used again.
class ECSBatchRules {
public:
	// Each of these returns why the node cannot be in a batch, or nothing.
	static String check_kind(const Node3D *p_node); // Its type and script.
	static String check_settings(const Node3D *p_node, bool p_is_below);
	static String check_values(const Node3D *p_node); // This uses the transform.
	// Everything about an object and what is below it, before it joins a batch.
	static String check_object(const Node3D *p_node);
	// The part of it that does not use any values. What is below an object and has a
	// '_process()' only matters to a running batch when that has its turn.
	static String check_member(const Node3D *p_node, bool p_is_joining);

	static bool hears_moves(const Node3D *p_node);

	// What to do when a signal of an object, or of a node below it, tells about a change.
	struct Listeners {
		Callable leaves; // It has no turn anymore.
		Callable runs_alone; // It still has its turn, but not in this batch.
		Callable script_below;
		Callable look; // Look again at what is below the object.
		Callable child;
	};
	static void watch(Node3D *p_node, bool p_is_below, const Listeners &p_listeners, bool p_enabled);
};
