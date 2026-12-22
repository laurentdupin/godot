/**************************************************************************/
/*  export_steps.h                                                        */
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

#include "editor/export/editor_export_platform.h"

// Runs the scripts of a preset around an export. A complete export is built in
// a temporary folder and only replaces the previous one when every step passed.
class ExportSteps {
	Ref<EditorExportPlatform> platform;
	Ref<EditorExportPreset> preset;
	bool debug = false;
	bool skip_scripts = false;
	String target;
	String output; // Where the export and the scripts write.
	String staging;
	int errors_before = 0;

	int _count_errors() const;
	Error _run_scripts(const String &p_commands, const String &p_when);
	Error _publish();

public:
	static Vector<String> get_commands(const String &p_text);
	static PackedStringArray get_plugins(const Ref<EditorExportPreset> &p_preset);
	static Error export_project(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path);

	const String &get_output() const { return output; }
	Error begin();
	Error finish(Error p_error);

	ExportSteps(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path, bool p_staged = false);
	~ExportSteps();
};
