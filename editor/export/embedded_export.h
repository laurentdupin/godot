/**************************************************************************/
/*  embedded_export.h                                                     */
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
#include "core/variant/dictionary.h"

namespace EmbeddedExport {
// These only read the index. They never extract a runtime.
Dictionary describe(const String &p_name);
bool has(const String &p_name);
// Explain why a built-in template cannot serve the request, or return an empty string.
// An empty configuration accepts templates holding either debug or release.
String check(const String &p_name, const Vector<String> &p_architectures = Vector<String>(), const String &p_configuration = String());
// List the runtimes of one platform (as named by EditorExportPlatform::get_os_name()), or of all platforms.
String summarize(const String &p_os_name = String());

String resolve(const String &p_name, String *r_error = nullptr);
// The path of a library that the editor holds, or an empty string.
String find_library(const String &p_name);
// The upscaler libraries for a platform. An empty upscaler name returns all of them.
Vector<String> get_upscalers(const String &p_os_name, const String &p_architecture, const String &p_upscaler = String());
// Copies the files that p_template needs.
Error copy_dependencies(const String &p_template, const String &p_destination);
} // namespace EmbeddedExport
