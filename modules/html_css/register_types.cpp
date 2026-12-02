/**************************************************************************/
/*  register_types.cpp                                                    */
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

#include "register_types.h"

#include "html_document.h"
#include "html_render_target.h"
#include "html_text_files.h"
#include "html_texture.h"
#include "html_view.h"
#include "html_view_output.h"

#include "core/object/class_db.h"

#if defined(DEBUG_ENABLED) && defined(HTML_CSS_USE_HCSR)
#include "backend/hcsr_performance_monitor.h"
#endif

#if defined(DEBUG_ENABLED) && defined(HTML_CSS_USE_HCSR_NEWEST)
#include "backend/hcsr_newest_performance_monitor.h"
#endif

#if defined(TOOLS_ENABLED) && defined(HTML_CSS_USE_HCSR)
#include "editor/html_package_export_plugin.h"
#include "editor/export/editor_export.h"
#include "editor/editor_node.h"

static void html_package_editor_init() {
	Ref<HTMLPackageExportPlugin> export_plugin;
	export_plugin.instantiate();
	EditorExport::get_singleton()->add_export_plugin(export_plugin);
}
#endif

#ifndef _3D_DISABLED
#include "html_surface_3d.h"
#endif

#ifdef TOOLS_ENABLED
#include "editor/editor_node.h"
#include "editor/html_css_syntax_highlighters.h"
#include "editor/script/script_editor_plugin.h"

static void html_css_text_editor_init() {
	// HTML and CSS files open in the script editor's text editor; these pick
	// themselves by file extension.
	ScriptEditor *script_editor = ScriptEditor::get_singleton();
	ERR_FAIL_NULL(script_editor);
	Ref<EditorHTMLSyntaxHighlighter> html_highlighter;
	html_highlighter.instantiate();
	script_editor->register_syntax_highlighter(html_highlighter);
	Ref<EditorCSSSyntaxHighlighter> css_highlighter;
	css_highlighter.instantiate();
	script_editor->register_syntax_highlighter(css_highlighter);
}
#endif

static Ref<ResourceFormatLoaderHTMLText> html_text_loader;
static Ref<ResourceFormatSaverHTMLText> html_text_saver;

void initialize_html_css_module(ModuleInitializationLevel p_level) {
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		// EditorSyntaxHighlighter is registered at the editor level.
		GDREGISTER_INTERNAL_CLASS(EditorHTMLSyntaxHighlighter);
		GDREGISTER_INTERNAL_CLASS(EditorCSSSyntaxHighlighter);
		return;
	}
#endif
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	GDREGISTER_CLASS(HTMLDocument);
	GDREGISTER_CLASS(HTMLFile);
	GDREGISTER_CLASS(CSSFile);
	html_text_loader.instantiate();
	ResourceLoader::add_resource_format_loader(html_text_loader);
	html_text_saver.instantiate();
	ResourceSaver::add_resource_format_saver(html_text_saver);
	GDREGISTER_CLASS(HTMLTexture2D);
	GDREGISTER_CLASS(HTMLRenderTarget);
	GDREGISTER_CLASS(HTMLView);
	GDREGISTER_CLASS(HTMLViewOutput);
#ifndef _3D_DISABLED
	GDREGISTER_CLASS(HTMLSurface3D);
#endif
#if defined(DEBUG_ENABLED) && defined(HTML_CSS_USE_HCSR)
	HCSRPerformanceMonitor::initialize();
#endif
#if defined(DEBUG_ENABLED) && defined(HTML_CSS_USE_HCSR_NEWEST)
	HCSRNewestPerformanceMonitor::initialize();
#endif
#if defined(TOOLS_ENABLED) && defined(HTML_CSS_USE_HCSR)
	EditorNode::add_init_callback(html_package_editor_init);
#endif
#ifdef TOOLS_ENABLED
	EditorNode::add_init_callback(html_css_text_editor_init);
#endif
}

void uninitialize_html_css_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	HTMLView::finalize_default_material();
	ResourceLoader::remove_resource_format_loader(html_text_loader);
	html_text_loader.unref();
	ResourceSaver::remove_resource_format_saver(html_text_saver);
	html_text_saver.unref();
#if defined(DEBUG_ENABLED) && defined(HTML_CSS_USE_HCSR)
	HCSRPerformanceMonitor::finalize();
#endif
#if defined(DEBUG_ENABLED) && defined(HTML_CSS_USE_HCSR_NEWEST)
	HCSRNewestPerformanceMonitor::finalize();
#endif
}
