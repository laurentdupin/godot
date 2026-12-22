/**************************************************************************/
/*  ecs_batch_rules.cpp                                                   */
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

#include "ecs_batch_rules.h"

#include "modules/gdscript/gdscript.h"
#include "scene/3d/light_3d.h"

bool ECSBatchRules::hears_moves(const Node3D *p_node) {
	return p_node->get_script_instance() && p_node->get_script_instance()->has_method(SNAME("_notification"));
}

String ECSBatchRules::check_kind(const Node3D *p_node) {
	const StringName type = p_node->get_class_name();
	// Of these, moving only changes the place where the renderer draws them.
	const bool known = type == SNAME("Node3D") || type == SNAME("Marker3D") || type == SNAME("MeshInstance3D") || type == SNAME("OmniLight3D") || type == SNAME("SpotLight3D") || type == SNAME("Sprite3D") || type == SNAME("AnimatedSprite3D") || type == SNAME("Label3D");
	if (!known) {
		return vformat("A '%s' must notice every move, which is not supported yet.", type);
	}
	if (hears_moves(p_node)) {
		return vformat("'%s' has a script with '_notification()'.", String(p_node->get_name()));
	}
	return String();
}

String ECSBatchRules::check_settings(const Node3D *p_node, bool p_is_below) {
	const bool drawn = Object::cast_to<VisualInstance3D>(p_node);
	const bool light = p_is_below && drawn && Object::cast_to<Light3D>(p_node);
	const char *problem = nullptr;
	if (p_node->is_local_transform_notification_enabled() || (!drawn && p_node->is_transform_notification_enabled())) {
		problem = "asked to hear about every move";
	} else if (drawn && !p_node->is_transform_notification_enabled()) {
		problem = "asked not to hear about moves, so it is drawn where it was"; // Drawn nodes need this to move at all.
	} else if (p_node->is_set_as_top_level()) {
		problem = "is top level";
	} else if (p_node->is_scale_disabled() != light) {
		problem = "has scaling disabled";
	} else if (p_node->is_physics_interpolated_and_enabled()) {
		problem = "uses physics interpolation";
	} else if (p_node->get_process_thread_group() != Node::PROCESS_THREAD_GROUP_INHERIT) {
		problem = "has its own thread group";
	} else if (p_is_below && p_node->is_processing()) {
		problem = "has its own '_process()'"; // It could be in a batch itself, but a node can only belong to one.
	} else if (!p_is_below && p_node->is_processing_internal()) {
		problem = "uses internal processing";
	}
	if (!problem) {
		return String();
	}
	// Without the name of the object, because many of them may have the same problem.
	return p_is_below ? vformat("'%s', which is below an object, %s.", String(p_node->get_name()), problem) : vformat("An object %s.", problem);
}

// A batch keeps rotation and scale, which cannot describe a skewed object.
String ECSBatchRules::check_values(const Node3D *p_node) {
	const Basis made = Basis::from_euler(p_node->get_rotation(), p_node->get_rotation_order()) * Basis::from_scale(p_node->get_scale());
	return made.is_equal_approx(p_node->get_basis()) ? String() : String("An object is skewed.");
}

String ECSBatchRules::check_member(const Node3D *p_node, bool p_is_joining) {
	LocalVector<const Node3D *> open;
	open.push_back(p_node);
	while (!open.is_empty()) {
		const Node3D *node = open[open.size() - 1];
		open.remove_at(open.size() - 1);
		String error = check_kind(node);
		if (error.is_empty() && (p_is_joining || node == p_node || node->can_process())) {
			error = check_settings(node, node != p_node);
		}
		if (!error.is_empty()) {
			return error;
		}
		for (int i = 0; i < node->get_child_count(); i++) {
			if (const Node3D *child = Object::cast_to<Node3D>(node->get_child(i))) {
				open.push_back(child);
			}
		}
	}
	return String();
}

String ECSBatchRules::check_object(const Node3D *p_node) {
	const ScriptInstance *instance = p_node->get_script_instance();
	if (!instance || instance->is_placeholder() || const_cast<ScriptInstance *>(instance)->get_language() != GDScriptLanguage::get_singleton()) {
		return "Only nodes with a CGD or GDScript script can be in a batch.";
	}
	if (p_node->is_moved_by_parent_batch()) {
		return "It is below an object of another batch.";
	}
	const String error = check_member(p_node, true);
	return error.is_empty() ? check_values(p_node) : error;
}

void ECSBatchRules::watch(Node3D *p_node, bool p_is_below, const Listeners &p_listeners, bool p_enabled) {
	const struct {
		StringName signal;
		const Callable &object;
		const Callable &below;
	} watched[] = {
		{ SNAME("tree_exiting"), p_listeners.leaves, p_listeners.look },
		{ SNAME("script_changed"), p_listeners.runs_alone, p_listeners.script_below },
		{ SNAME("visibility_changed"), p_listeners.look, p_listeners.look },
		{ SNAME("child_entered_tree"), p_listeners.child, p_listeners.child },
	};
	for (const auto &E : watched) {
		const Callable &listener = p_is_below ? E.below : E.object;
		if (p_enabled) {
			p_node->connect(E.signal, listener);
		} else {
			p_node->disconnect(E.signal, listener);
		}
	}
}
