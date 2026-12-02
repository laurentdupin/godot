/**************************************************************************/
/*  html_css_syntax_highlighters.cpp                                      */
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

#include "html_css_syntax_highlighters.h"

#include "core/string/char_utils.h"
#include "editor/settings/editor_settings.h"
#include "scene/gui/text_edit.h"

void HTMLCSSPalette::load_from_editor_settings() {
	text = EDITOR_GET("text_editor/theme/highlighting/text_color");
	symbol = EDITOR_GET("text_editor/theme/highlighting/symbol_color");
	keyword = EDITOR_GET("text_editor/theme/highlighting/keyword_color");
	control_flow = EDITOR_GET("text_editor/theme/highlighting/control_flow_keyword_color");
	comment = EDITOR_GET("text_editor/theme/highlighting/comment_color");
	string = EDITOR_GET("text_editor/theme/highlighting/string_color");
	number = EDITOR_GET("text_editor/theme/highlighting/number_color");
	function = EDITOR_GET("text_editor/theme/highlighting/function_color");
	member = EDITOR_GET("text_editor/theme/highlighting/member_variable_color");
	base_type = EDITOR_GET("text_editor/theme/highlighting/base_type_color");
	engine_type = EDITOR_GET("text_editor/theme/highlighting/engine_type_color");
	user_type = EDITOR_GET("text_editor/theme/highlighting/user_type_color");
}

namespace {

// Builds TextEdit's per-line color map: column -> { "color": Color }, one entry
// per color change.
struct ColorEmitter {
	Dictionary &map;
	bool has_last = false;
	Color last;

	explicit ColorEmitter(Dictionary &r_map) :
			map(r_map) {}

	void emit(int p_column, const Color &p_color) {
		if (has_last && last == p_color) {
			return;
		}
		Dictionary entry;
		entry["color"] = p_color;
		map[p_column] = entry;
		last = p_color;
		has_last = true;
	}
};

bool is_space(char32_t p_char) {
	return p_char == ' ' || p_char == '\t' || p_char == '\r' || p_char == '\n' || p_char == '\f';
}

bool is_ident_start(char32_t p_char) {
	return is_ascii_alphabet_char(p_char) || p_char == '_' || p_char == '-' || p_char == '\\' || p_char >= 0x80;
}

bool is_ident_char(char32_t p_char) {
	return is_ident_start(p_char) || is_digit(p_char);
}

int read_ident(const String &p_line, int p_from, int p_to) {
	int i = p_from;
	while (i < p_to && is_ident_char(p_line[i])) {
		i += (p_line[i] == '\\' && i + 1 < p_to) ? 2 : 1;
	}
	return MIN(i, p_to);
}

bool starts_number(const String &p_line, int p_at, int p_to) {
	const char32_t c = p_line[p_at];
	if (is_digit(c)) {
		return true;
	}
	const char32_t next = p_at + 1 < p_to ? p_line[p_at + 1] : 0;
	return (c == '.' || c == '-' || c == '+') && is_digit(next);
}

// A number with its unit (`12px`, `-.5em`, `50%`).
int read_number(const String &p_line, int p_from, int p_to) {
	int i = p_from + 1;
	while (i < p_to && (is_digit(p_line[i]) || p_line[i] == '.')) {
		i++;
	}
	while (i < p_to && (is_ascii_alphabet_char(p_line[i]) || p_line[i] == '%')) {
		i++;
	}
	return i;
}

// Inside a declaration block, a token that is followed by `{` before `;` or `}`
// starts a nested rule (`&:hover {`, `.child {`), not a declaration.
bool starts_nested_rule(const String &p_line, int p_from, int p_to) {
	for (int i = p_from; i < p_to; i++) {
		const char32_t c = p_line[i];
		if (c == '{') {
			return true;
		}
		if (c == ';' || c == '}') {
			return false;
		}
	}
	return false;
}

bool is_group_at_rule(const String &p_name) {
	return p_name == "media" || p_name == "supports" || p_name == "container" || p_name == "layer" || p_name == "document" ||
			p_name == "keyframes" || p_name == "-webkit-keyframes" || p_name == "scope" || p_name == "starting-style";
}

void highlight_css(const String &p_line, int p_from, int p_to, CSSLexState &s, const HTMLCSSPalette &c, ColorEmitter &e) {
	bool in_attribute_selector = false;
	int i = p_from;
	while (i < p_to) {
		const char32_t ch = p_line[i];
		const char32_t next = i + 1 < p_to ? p_line[i + 1] : 0;

		if (s.in_comment) {
			e.emit(i, c.comment);
			const int end = p_line.find("*/", i);
			if (end < 0 || end + 2 > p_to) {
				return;
			}
			i = end + 2;
			s.in_comment = false;
			continue;
		}
		if (ch == '/' && next == '*') {
			e.emit(i, c.comment);
			s.in_comment = true;
			i += 2;
			continue;
		}
		if (ch == '"' || ch == '\'') {
			e.emit(i, c.string);
			int j = i + 1;
			while (j < p_to && p_line[j] != ch) {
				j += p_line[j] == '\\' ? 2 : 1;
			}
			i = MIN(j + 1, p_to);
			continue;
		}
		if (is_space(ch)) {
			i++;
			continue;
		}
		if (ch == '{') {
			e.emit(i, c.symbol);
			const bool rules = s.at_prelude && s.at_group;
			if (s.depth < 31) {
				if (rules) {
					s.rule_blocks |= 1u << s.depth;
				} else {
					s.rule_blocks &= ~(1u << s.depth);
				}
				s.depth++;
			}
			s.mode = rules ? CSSLexState::PRELUDE : CSSLexState::PROPERTY;
			s.at_prelude = false;
			s.at_group = false;
			in_attribute_selector = false;
			i++;
			continue;
		}
		if (ch == '}') {
			e.emit(i, c.symbol);
			if (s.depth > 0) {
				s.depth--;
			}
			const bool parent_holds_rules = s.depth == 0 || ((s.rule_blocks >> (s.depth - 1)) & 1u);
			s.mode = parent_holds_rules ? CSSLexState::PRELUDE : CSSLexState::PROPERTY;
			s.at_prelude = false;
			s.at_group = false;
			i++;
			continue;
		}
		if (ch == ';') {
			e.emit(i, c.symbol);
			if (s.mode == CSSLexState::VALUE) {
				s.mode = CSSLexState::PROPERTY;
			}
			s.at_prelude = false;
			s.at_group = false;
			i++;
			continue;
		}
		if (ch == '@' && is_ident_start(next)) {
			const int end = read_ident(p_line, i + 1, p_to);
			e.emit(i, c.control_flow);
			s.at_prelude = true;
			s.at_group = is_group_at_rule(p_line.substr(i + 1, end - i - 1).to_lower());
			s.mode = CSSLexState::PRELUDE;
			i = end;
			continue;
		}

		if (s.mode == CSSLexState::PROPERTY) {
			if (starts_nested_rule(p_line, i, p_to)) {
				s.mode = CSSLexState::PRELUDE;
				continue; // Lex this token as a selector.
			}
			if (is_ident_start(ch)) {
				const int end = read_ident(p_line, i, p_to);
				e.emit(i, c.member);
				i = end;
				continue;
			}
			e.emit(i, c.symbol);
			if (ch == ':') {
				s.mode = CSSLexState::VALUE;
			}
			i++;
			continue;
		}

		if (s.mode == CSSLexState::VALUE) {
			if (starts_number(p_line, i, p_to)) {
				e.emit(i, c.number);
				i = read_number(p_line, i, p_to);
				continue;
			}
			if (ch == '#') {
				int j = i + 1;
				while (j < p_to && is_ident_char(p_line[j])) {
					j++;
				}
				e.emit(i, c.number);
				i = j;
				continue;
			}
			if (ch == '!') {
				int j = i + 1;
				while (j < p_to && is_space(p_line[j])) {
					j++;
				}
				const int end = read_ident(p_line, j, p_to);
				e.emit(i, c.control_flow);
				i = end > j ? end : i + 1;
				continue;
			}
			if (is_ident_start(ch)) {
				const int end = read_ident(p_line, i, p_to);
				const bool function = end < p_to && p_line[end] == '(';
				const bool url = function && p_line.substr(i, end - i).to_lower() == "url";
				e.emit(i, function ? c.function : c.base_type);
				i = end;
				if (url) {
					// An unquoted url(...) argument is a string.
					int j = end + 1;
					while (j < p_to && is_space(p_line[j])) {
						j++;
					}
					if (j < p_to && p_line[j] != '"' && p_line[j] != '\'' && p_line[j] != ')') {
						e.emit(end, c.symbol);
						int close = j;
						while (close < p_to && p_line[close] != ')') {
							close++;
						}
						e.emit(j, c.string);
						i = close;
					}
				}
				continue;
			}
			e.emit(i, c.symbol);
			i++;
			continue;
		}

		// PRELUDE: an at-rule prelude or selectors.
		if (s.at_prelude) {
			if (starts_number(p_line, i, p_to)) {
				e.emit(i, c.number);
				i = read_number(p_line, i, p_to);
				continue;
			}
			if (is_ident_start(ch)) {
				const int end = read_ident(p_line, i, p_to);
				const String word = p_line.substr(i, end - i).to_lower();
				const bool logical = word == "and" || word == "not" || word == "only" || word == "or";
				e.emit(i, logical ? c.keyword : c.text);
				i = end;
				continue;
			}
			e.emit(i, c.symbol);
			i++;
			continue;
		}
		if (ch == '.' && is_ident_start(next)) {
			e.emit(i, c.engine_type);
			i = read_ident(p_line, i + 1, p_to);
			continue;
		}
		if (ch == '#' && is_ident_char(next)) {
			e.emit(i, c.user_type);
			i = read_ident(p_line, i + 1, p_to);
			continue;
		}
		if (ch == ':') {
			int j = i + 1;
			if (j < p_to && p_line[j] == ':') {
				j++;
			}
			if (j < p_to && is_ident_start(p_line[j])) {
				e.emit(i, c.function);
				i = read_ident(p_line, j, p_to);
				continue;
			}
		}
		if (ch == '[' || ch == ']') {
			in_attribute_selector = ch == '[';
			e.emit(i, c.symbol);
			i++;
			continue;
		}
		if (is_digit(ch)) { // Keyframe selectors such as `50%`.
			e.emit(i, c.number);
			i = read_number(p_line, i, p_to);
			continue;
		}
		if (is_ident_start(ch)) {
			e.emit(i, in_attribute_selector ? c.member : c.keyword);
			i = read_ident(p_line, i, p_to);
			continue;
		}
		e.emit(i, c.symbol);
		i++;
	}
}

void highlight_html(const String &p_line, HTMLLexState &s, const HTMLCSSPalette &c, ColorEmitter &e) {
	const int len = p_line.length();
	int i = 0;
	while (i < len) {
		switch (s.mode) {
			case HTMLLexState::COMMENT: {
				e.emit(i, c.comment);
				const int end = p_line.find("-->", i);
				if (end < 0) {
					i = len;
				} else {
					i = end + 3;
					s.mode = HTMLLexState::TEXT;
				}
			} break;
			case HTMLLexState::DECLARATION: {
				e.emit(i, c.control_flow);
				const int end = p_line.find_char('>', i);
				if (end < 0) {
					i = len;
				} else {
					i = end + 1;
					s.mode = HTMLLexState::TEXT;
				}
			} break;
			case HTMLLexState::STYLE: {
				const int end = p_line.findn("</style", i);
				const int stop = end < 0 ? len : end;
				highlight_css(p_line, i, stop, s.css, c, e);
				i = stop;
				if (end >= 0) {
					s.mode = HTMLLexState::TEXT;
				}
			} break;
			case HTMLLexState::SCRIPT: {
				e.emit(i, c.text);
				const int end = p_line.findn("</script", i);
				if (end < 0) {
					i = len;
				} else {
					i = end;
					s.mode = HTMLLexState::TEXT;
				}
			} break;
			case HTMLLexState::ATTRIBUTE_VALUE: {
				const int end = p_line.find_char(s.quote, i);
				const int stop = end < 0 ? len : end;
				if (s.style_attribute) {
					highlight_css(p_line, i, stop, s.css, c, e);
				} else {
					e.emit(i, c.string);
				}
				if (end < 0) {
					i = len;
				} else {
					e.emit(end, c.string);
					i = end + 1;
					s.mode = HTMLLexState::TAG;
					s.quote = 0;
					s.style_attribute = false;
				}
			} break;
			case HTMLLexState::TAG: {
				const char32_t ch = p_line[i];
				const char32_t next = i + 1 < len ? p_line[i + 1] : 0;
				if (is_space(ch)) {
					i++;
					break;
				}
				if (ch == '>' || (ch == '/' && next == '>')) {
					e.emit(i, c.symbol);
					const bool self_closing = ch == '/';
					i += self_closing ? 2 : 1;
					s.mode = HTMLLexState::TEXT;
					if (!s.end_tag && !self_closing && s.pending_raw == HTMLLexState::RAW_STYLE) {
						s.mode = HTMLLexState::STYLE;
						s.css = CSSLexState();
					} else if (!s.end_tag && !self_closing && s.pending_raw == HTMLLexState::RAW_SCRIPT) {
						s.mode = HTMLLexState::SCRIPT;
					}
					s.pending_raw = HTMLLexState::RAW_NONE;
					s.expecting_value = false;
					s.style_attribute = false;
					break;
				}
				if (ch == '=') {
					e.emit(i, c.symbol);
					s.expecting_value = true;
					i++;
					break;
				}
				if (s.expecting_value) {
					s.expecting_value = false;
					if (ch == '"' || ch == '\'') {
						e.emit(i, c.string);
						s.quote = ch;
						s.mode = HTMLLexState::ATTRIBUTE_VALUE;
						if (s.style_attribute) {
							s.css = CSSLexState();
							s.css.mode = CSSLexState::PROPERTY;
						}
						i++;
						break;
					}
					int j = i;
					while (j < len && !is_space(p_line[j]) && p_line[j] != '>') {
						j++;
					}
					e.emit(i, c.string);
					i = j;
					s.style_attribute = false;
					break;
				}
				int j = i;
				while (j < len && !is_space(p_line[j]) && p_line[j] != '>' && p_line[j] != '=' && p_line[j] != '"' && p_line[j] != '\'' &&
						!(p_line[j] == '/' && j + 1 < len && p_line[j + 1] == '>')) {
					j++;
				}
				if (j == i) {
					e.emit(i, c.symbol);
					i++;
					break;
				}
				e.emit(i, c.member);
				s.style_attribute = p_line.substr(i, j - i).to_lower() == "style";
				i = j;
			} break;
			case HTMLLexState::TEXT:
			default: {
				const char32_t ch = p_line[i];
				if (ch == '<') {
					if (p_line.substr(i, 4) == "<!--") {
						e.emit(i, c.comment);
						s.mode = HTMLLexState::COMMENT;
						i += 4;
						break;
					}
					const char32_t next = i + 1 < len ? p_line[i + 1] : 0;
					if (next == '!' || next == '?') {
						e.emit(i, c.control_flow);
						s.mode = HTMLLexState::DECLARATION;
						i += 2;
						break;
					}
					const bool end_tag = next == '/';
					const int name_start = i + (end_tag ? 2 : 1);
					if (name_start < len && is_ascii_alphabet_char(p_line[name_start])) {
						e.emit(i, c.symbol);
						int j = name_start;
						while (j < len && (is_ascii_alphanumeric_char(p_line[j]) || p_line[j] == '-' || p_line[j] == '_' || p_line[j] == ':' || p_line[j] == '.')) {
							j++;
						}
						e.emit(name_start, c.keyword);
						const String name = p_line.substr(name_start, j - name_start).to_lower();
						s.mode = HTMLLexState::TAG;
						s.end_tag = end_tag;
						s.expecting_value = false;
						s.style_attribute = false;
						s.pending_raw = HTMLLexState::RAW_NONE;
						if (!end_tag && name == "style") {
							s.pending_raw = HTMLLexState::RAW_STYLE;
						} else if (!end_tag && name == "script") {
							s.pending_raw = HTMLLexState::RAW_SCRIPT;
						}
						i = j;
						break;
					}
				}
				if (ch == '&') {
					int j = i + 1;
					while (j < len && j - i < 32 && (is_ascii_alphanumeric_char(p_line[j]) || p_line[j] == '#')) {
						j++;
					}
					if (j < len && j > i + 1 && p_line[j] == ';') {
						e.emit(i, c.number);
						i = j + 1;
						break;
					}
				}
				e.emit(i, c.text);
				int j = i + 1;
				while (j < len && p_line[j] != '<' && p_line[j] != '&') {
					j++;
				}
				i = j;
			} break;
		}
	}
}

} // namespace

// CSS

void EditorCSSSyntaxHighlighter::_update_cache() {
	palette.load_from_editor_settings();
	line_end_states.clear();
}

Dictionary EditorCSSSyntaxHighlighter::_highlight_line(int p_line, CSSLexState &r_state) const {
	Dictionary map;
	if (text_edit == nullptr) {
		return map;
	}
	const String line = text_edit->get_line_with_ime(p_line);
	ColorEmitter emitter(map);
	highlight_css(line, 0, line.length(), r_state, palette, emitter);
	return map;
}

Dictionary EditorCSSSyntaxHighlighter::_get_line_syntax_highlighting_impl(int p_line) {
	// Lines are lexed in order from the last line whose end state is known,
	// as comments and blocks carry state across lines.
	CSSLexState state;
	int known = p_line - 1;
	while (known >= 0 && !line_end_states.has(known)) {
		known--;
	}
	if (known >= 0) {
		state = line_end_states[known];
	}
	for (int line = known + 1; line < p_line; line++) {
		_highlight_line(line, state);
		line_end_states[line] = state;
	}
	Dictionary result = _highlight_line(p_line, state);
	line_end_states[p_line] = state;
	return result;
}

Ref<EditorSyntaxHighlighter> EditorCSSSyntaxHighlighter::_create() const {
	Ref<EditorCSSSyntaxHighlighter> highlighter;
	highlighter.instantiate();
	return highlighter;
}

// HTML

void EditorHTMLSyntaxHighlighter::_update_cache() {
	palette.load_from_editor_settings();
	line_end_states.clear();
}

Dictionary EditorHTMLSyntaxHighlighter::_highlight_line(int p_line, HTMLLexState &r_state) const {
	Dictionary map;
	if (text_edit == nullptr) {
		return map;
	}
	const String line = text_edit->get_line_with_ime(p_line);
	ColorEmitter emitter(map);
	highlight_html(line, r_state, palette, emitter);
	return map;
}

Dictionary EditorHTMLSyntaxHighlighter::_get_line_syntax_highlighting_impl(int p_line) {
	HTMLLexState state;
	int known = p_line - 1;
	while (known >= 0 && !line_end_states.has(known)) {
		known--;
	}
	if (known >= 0) {
		state = line_end_states[known];
	}
	for (int line = known + 1; line < p_line; line++) {
		_highlight_line(line, state);
		line_end_states[line] = state;
	}
	Dictionary result = _highlight_line(p_line, state);
	line_end_states[p_line] = state;
	return result;
}

Ref<EditorSyntaxHighlighter> EditorHTMLSyntaxHighlighter::_create() const {
	Ref<EditorHTMLSyntaxHighlighter> highlighter;
	highlighter.instantiate();
	return highlighter;
}
