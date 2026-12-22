/**************************************************************************/
/*  ecs_debugger_plugin.cpp                                               */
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

#include "ecs_debugger_plugin.h"

#include "core/object/callable_mp.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/label.h"
#include "scene/gui/tree.h"

/* The tab in the debugger */

ECSStatusPanel::ECSStatusPanel() {
	set_name(TTRC("ECS"));
	info = memnew(Label);
	info->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	info->set_custom_minimum_size(Size2(300 * EDSCALE, 0));
	add_child(info);
	tree = memnew(Tree);
	tree->set_v_size_flags(SIZE_EXPAND_FILL);
	tree->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED);
	tree->set_hide_root(true);
	tree->set_columns(5);
	tree->set_column_titles_visible(true);
	const String titles[5] = { TTR("Script"), TTR("Nodes"), TTR("Runs As"), TTR("Time (ms)"), TTR("Why") };
	const int widths[5] = { 220, 70, 90, 80, 300 };
	for (int i = 0; i < 5; i++) {
		tree->set_column_title(i, titles[i]);
		tree->set_column_title_alignment(i, HORIZONTAL_ALIGNMENT_LEFT);
		tree->set_column_custom_minimum_width(i, widths[i] * EDSCALE);
		tree->set_column_expand(i, i == 0 || i == 4);
		tree->set_column_clip_content(i, true);
	}
	tree->set_column_expand_ratio(4, 3);
	add_child(tree);
	stopped();
}

void ECSStatusPanel::started() {
	scenes.clear();
	tree->clear();
	info->set_text(TTR("The running game has no ECSScene."));
}

void ECSStatusPanel::stopped() {
	if (scenes.is_empty()) {
		info->set_text(TTR("Run a project with an ECSScene to see which scripts run in batches."));
	}
}

void ECSStatusPanel::show_status(const String &p_scene, const Array &p_status) {
	scenes[p_scene] = p_status;
	_update();
}

void ECSStatusPanel::_update() {
	tree->clear();
	TreeItem *root = tree->create_item();
	int in_batches = 0;
	int all = 0;
	for (const KeyValue<String, Array> &scene : scenes) {
		TreeItem *top = tree->create_item(root);
		top->set_text(0, scene.key);
		for (const Variant &line : scene.value) {
			const Dictionary entry = line;
			const int count = entry.get("count", 0);
			const bool batch = entry.get("batch", false);
			const String script = entry.get("script", String());
			all += count;
			in_batches += batch ? count : 0;
			TreeItem *item = tree->create_item(top);
			item->set_text(0, script.is_empty() ? TTR("(no script file)") : script.get_file());
			item->set_tooltip_text(0, vformat(TTR("%s, below '%s'"), script, String(entry.get("parent", String()))));
			item->set_text(1, itos(count));
			item->set_text(2, batch ? TTR("Batch") : TTR("One by one"));
			item->set_custom_color(2, get_theme_color(batch ? SNAME("success_color") : SNAME("warning_color"), SNAME("Editor")));
			if (batch) {
				const Dictionary timings = entry.get("timings", Dictionary());
				const double time = double(timings.get("objects", 0.0)) + double(timings.get("script", 0.0)) + double(timings.get("redo", 0.0));
				item->set_text(3, String::num(time, 3).pad_decimals(3));
				item->set_tooltip_text(3, vformat(TTR("Script %.3f ms, taking over changes %.3f ms, drawing %.3f ms"), timings.get("script", 0.0), timings.get("objects", 0.0), timings.get("drawing", 0.0)));
				item->set_tooltip_text(2, entry.get("report", String()));
			}
			item->set_text(4, entry.get("reason", String()));
			item->set_tooltip_text(4, entry.get("reason", String()));
		}
	}
	info->set_text(vformat(TTR("%d of %d nodes with a running script are in batches."), in_batches, all));
}

/* Plugins */

bool ECSDebuggerPlugin::capture(const String &p_message, const Array &p_data, int p_session) {
	if (p_message != "ecs:status" || p_data.size() != 2 || !panels.has(p_session)) {
		return false;
	}
	panels[p_session]->show_status(p_data[0], p_data[1]);
	return true;
}

void ECSDebuggerPlugin::setup_session(int p_session) {
	Ref<EditorDebuggerSession> session = get_session(p_session);
	ERR_FAIL_COND(session.is_null());
	ECSStatusPanel *panel = memnew(ECSStatusPanel);
	panels[p_session] = panel;
	session->connect("started", callable_mp(panel, &ECSStatusPanel::started));
	session->connect("stopped", callable_mp(panel, &ECSStatusPanel::stopped));
	session->add_session_tab(panel);
}

ECSEditorPlugin::ECSEditorPlugin() {
	debugger.instantiate();
}

void ECSEditorPlugin::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
			add_debugger_plugin(debugger);
			break;
		case NOTIFICATION_EXIT_TREE:
			remove_debugger_plugin(debugger);
			break;
	}
}
