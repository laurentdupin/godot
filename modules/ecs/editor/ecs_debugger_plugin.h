/**************************************************************************/
/*  ecs_debugger_plugin.h                                                 */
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

#include "editor/debugger/editor_debugger_plugin.h"
#include "editor/plugins/editor_plugin.h"
#include "scene/gui/box_container.h"

class Label;
class Tree;

// Shows which scripts of a running ECSScene run in batches, and why others do not.
class ECSStatusPanel : public VBoxContainer {
	GDCLASS(ECSStatusPanel, VBoxContainer);

	Label *info = nullptr;
	Tree *tree = nullptr;
	HashMap<String, Array> scenes;

	void _update();

public:
	void started();
	void stopped();
	void show_status(const String &p_scene, const Array &p_status);

	ECSStatusPanel();
};

class ECSDebuggerPlugin : public EditorDebuggerPlugin {
	GDCLASS(ECSDebuggerPlugin, EditorDebuggerPlugin);

	HashMap<int, ECSStatusPanel *> panels;

public:
	virtual bool has_capture(const String &p_capture) const override { return p_capture == "ecs"; }
	virtual bool capture(const String &p_message, const Array &p_data, int p_session) override;
	virtual void setup_session(int p_session) override;
};

class ECSEditorPlugin : public EditorPlugin {
	GDCLASS(ECSEditorPlugin, EditorPlugin);

	Ref<ECSDebuggerPlugin> debugger;

protected:
	void _notification(int p_what);

public:
	virtual String get_plugin_name() const override { return "ECS"; }

	ECSEditorPlugin();
};
