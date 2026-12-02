/**************************************************************************/
/*  html_css_syntax_highlighters.h                                        */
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

#include "editor/script/syntax_highlighters.h"

#include "core/templates/hash_map.h"

// Colors read from the editor's text editor theme settings.
struct HTMLCSSPalette {
	Color text;
	Color symbol;
	Color keyword;
	Color control_flow;
	Color comment;
	Color string;
	Color number;
	Color function;
	Color member;
	Color base_type;
	Color engine_type;
	Color user_type;

	void load_from_editor_settings();
};

// Lexer state at a line boundary. CSS state is also used inside HTML.
struct CSSLexState {
	enum Mode : uint8_t {
		PRELUDE, // Selectors or an at-rule prelude.
		PROPERTY, // Declaration block, before a property's ':'.
		VALUE, // After ':' until ';' or '}'.
	};
	Mode mode = PRELUDE;
	bool in_comment = false;
	bool at_prelude = false; // After an at-rule name, until '{' or ';'.
	bool at_group = false; // That at-rule's block holds rules (@media, @supports...).
	uint8_t depth = 0;
	uint32_t rule_blocks = 0; // Bit d set: the block opened at depth d holds rules.
};

struct HTMLLexState {
	enum Mode : uint8_t {
		TEXT,
		COMMENT, // <!-- ... -->
		DECLARATION, // <!doctype ...> and <? ... >
		TAG, // Inside a start or end tag, after its name.
		ATTRIBUTE_VALUE, // Inside a quoted attribute value.
		STYLE, // Raw CSS content of <style>.
		SCRIPT, // Raw content of <script>.
	};
	enum Raw : uint8_t {
		RAW_NONE,
		RAW_STYLE,
		RAW_SCRIPT,
	};
	Mode mode = TEXT;
	Raw pending_raw = RAW_NONE; // Raw content that follows the current start tag.
	char32_t quote = 0;
	bool end_tag = false;
	bool expecting_value = false;
	bool style_attribute = false; // The current attribute is `style`: its value is CSS.
	CSSLexState css;
};

class EditorCSSSyntaxHighlighter : public EditorSyntaxHighlighter {
	GDCLASS(EditorCSSSyntaxHighlighter, EditorSyntaxHighlighter)

	HTMLCSSPalette palette;
	HashMap<int, CSSLexState> line_end_states;

	Dictionary _highlight_line(int p_line, CSSLexState &r_state) const;

public:
	virtual void _update_cache() override;
	virtual void _clear_highlighting_cache() override { line_end_states.clear(); }
	virtual Dictionary _get_line_syntax_highlighting_impl(int p_line) override;

	virtual PackedStringArray _get_supported_languages() const override { return PackedStringArray{ "css" }; }
	virtual String _get_name() const override { return "CSS"; }
	virtual Ref<EditorSyntaxHighlighter> _create() const override;
};

class EditorHTMLSyntaxHighlighter : public EditorSyntaxHighlighter {
	GDCLASS(EditorHTMLSyntaxHighlighter, EditorSyntaxHighlighter)

	HTMLCSSPalette palette;
	HashMap<int, HTMLLexState> line_end_states;

	Dictionary _highlight_line(int p_line, HTMLLexState &r_state) const;

public:
	virtual void _update_cache() override;
	virtual void _clear_highlighting_cache() override { line_end_states.clear(); }
	virtual Dictionary _get_line_syntax_highlighting_impl(int p_line) override;

	virtual PackedStringArray _get_supported_languages() const override { return PackedStringArray{ "html", "htm" }; }
	virtual String _get_name() const override { return "HTML"; }
	virtual Ref<EditorSyntaxHighlighter> _create() const override;
};
