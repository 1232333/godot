/**************************************************************************/
/*  zhscript_transpiler.cpp                                               */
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

#include "zhscript_transpiler.h"

#include <cstdint>
#include <map>

namespace zhscript {

const char *const GENERATED_MARKER = "# [ZhScript] This file is generated from the .zs file next to it. Edit that instead.";

namespace {

typedef std::u32string U32;

// ---- UTF-8 <-> UTF-32 -------------------------------------------------------

U32 decode(const std::string &p_s) {
	U32 out;
	size_t i = 0;
	while (i < p_s.size()) {
		unsigned char c = (unsigned char)p_s[i];
		char32_t cp;
		int n;
		if (c < 0x80) {
			cp = c;
			n = 1;
		} else if ((c >> 5) == 0x6) {
			cp = c & 0x1F;
			n = 2;
		} else if ((c >> 4) == 0xE) {
			cp = c & 0x0F;
			n = 3;
		} else if ((c >> 3) == 0x1E) {
			cp = c & 0x07;
			n = 4;
		} else {
			// Invalid lead byte: keep it as U+FFFD instead of failing.
			out.push_back(0xFFFD);
			i++;
			continue;
		}
		if (i + n > p_s.size()) {
			out.push_back(0xFFFD);
			break;
		}
		bool ok = true;
		for (int k = 1; k < n; k++) {
			unsigned char cc = (unsigned char)p_s[i + k];
			if ((cc & 0xC0) != 0x80) {
				ok = false;
				break;
			}
			cp = (cp << 6) | (cc & 0x3F);
		}
		out.push_back(ok ? cp : (char32_t)0xFFFD);
		i += ok ? n : 1;
	}
	return out;
}

void append_utf8(std::string &r_out, char32_t p_cp) {
	if (p_cp < 0x80) {
		r_out.push_back((char)p_cp);
	} else if (p_cp < 0x800) {
		r_out.push_back((char)(0xC0 | (p_cp >> 6)));
		r_out.push_back((char)(0x80 | (p_cp & 0x3F)));
	} else if (p_cp < 0x10000) {
		r_out.push_back((char)(0xE0 | (p_cp >> 12)));
		r_out.push_back((char)(0x80 | ((p_cp >> 6) & 0x3F)));
		r_out.push_back((char)(0x80 | (p_cp & 0x3F)));
	} else {
		r_out.push_back((char)(0xF0 | (p_cp >> 18)));
		r_out.push_back((char)(0x80 | ((p_cp >> 12) & 0x3F)));
		r_out.push_back((char)(0x80 | ((p_cp >> 6) & 0x3F)));
		r_out.push_back((char)(0x80 | (p_cp & 0x3F)));
	}
}

std::string encode(const U32 &p_s) {
	std::string out;
	for (char32_t c : p_s) {
		append_utf8(out, c);
	}
	return out;
}

U32 u(const char *p_utf8) {
	return decode(p_utf8);
}

// ---- Character classes ------------------------------------------------------

// Full-width ASCII variants (U+FF01..FF5E) map to U+0021..007E.
char32_t fold_fullwidth(char32_t c) {
	if (c >= 0xFF01 && c <= 0xFF5E) {
		return c - 0xFEE0;
	}
	return c;
}

bool is_ascii_ident(char32_t c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// Anything non-ASCII that is not punctuation/symbol/space counts as part of a word,
// so Chinese identifiers (and keywords) form one token.
bool is_ident(char32_t c) {
	if (c < 0x80) {
		return is_ascii_ident(c);
	}
	if (c < 0xC0 || c == 0xD7 || c == 0xF7) { // Latin-1 punctuation and symbols, multiply/divide signs.
		return false;
	}
	if (c >= 0x2000 && c <= 0x2BFF) { // Punctuation, arrows, math operators, symbols.
		return false;
	}
	if (c >= 0x3000 && c <= 0x303F) { // CJK symbols and punctuation.
		return false;
	}
	if (c >= 0xFF00 && c <= 0xFFEF) { // Full-width forms: handled by fold_fullwidth().
		return false;
	}
	if (c == 0xFFFD) {
		return false;
	}
	return true;
}

// Replacement for a punctuation code point outside strings and comments. nullptr = no change.
const char *map_punct(char32_t c) {
	switch (c) {
		case 0x3001: // 、
			return ",";
		case 0x3002: // 。
			return ".";
		case 0x2192: // →
			return "->";
		case 0x2264: // ≤
			return "<=";
		case 0x2265: // ≥
			return ">=";
		case 0x2260: // ≠
			return "!=";
		case 0x00D7: // ×
			return "*";
		case 0x00F7: // ÷
			return "/";
		case 0x2026: // …
			return "...";
		default:
			return nullptr;
	}
}

// ---- Vocabulary -------------------------------------------------------------

struct Vocabulary {
	std::map<U32, std::string> keywords; // whole-token replacements
	std::map<U32, std::string> lifecycle; // only after `func`
	Vocabulary() {
		struct E {
			const char *zh;
			const char *gd;
		};
		static const E kw[] = {
			// Statements
			{ "函数", "func" },
			{ "静态", "static" },
			{ "如果", "if" },
			{ "否则如果", "elif" },
			{ "否则", "else" },
			{ "当", "while" },
			{ "对于", "for" },
			{ "在", "in" },
			{ "返回", "return" },
			{ "跳出", "break" },
			{ "继续", "continue" },
			{ "通过", "pass" },
			{ "匹配", "match" },
			{ "变量", "var" },
			{ "常量", "const" },
			{ "继承", "extends" },
			{ "类名", "class_name" },
			{ "内部类", "class" },
			{ "信号", "signal" },
			{ "枚举", "enum" },
			{ "断言", "assert" },
			{ "等待", "await" },
			{ "预加载", "preload" },
			// Operators / literals
			{ "并且", "and" },
			{ "或者", "or" },
			{ "非", "not" },
			{ "是", "is" },
			{ "作为", "as" },
			{ "真", "true" },
			{ "假", "false" },
			{ "空", "null" },
			{ "自身", "self" },
			{ "父类", "super" },
			// Annotations
			{ "导出", "@export" },
			{ "导出范围", "@export_range" },
			{ "导出枚举", "@export_enum" },
			{ "就绪时", "@onready" },
			{ "工具", "@tool" },
			// Types
			{ "整数", "int" },
			{ "浮点", "float" },
			{ "字符串", "String" },
			{ "布尔", "bool" },
			{ "数组", "Array" },
			{ "字典", "Dictionary" },
			{ "无返回值", "void" },
			{ "向量2", "Vector2" },
			{ "向量3", "Vector3" },
			{ "颜色", "Color" },
			{ "节点", "Node" },
			{ "节点2D", "Node2D" },
			{ "节点3D", "Node3D" },
			// Common built-ins
			{ "打印", "print" },
			{ "范围", "range" },
			{ "长度", "len" },
			{ "绝对值", "abs" },
			{ "最大值", "max" },
			{ "最小值", "min" },
			{ "限制", "clamp" },
			{ "转字符串", "str" },
			{ "转整数", "int" },
			{ "转浮点", "float" },
			{ "随机浮点", "randf" },
			{ "随机整数", "randi" },
		};
		for (const E &e : kw) {
			keywords[u(e.zh)] = e.gd;
		}
		static const E lc[] = {
			{ "初始化", "_init" },
			{ "准备好", "_ready" },
			{ "每帧", "_process" },
			{ "物理帧", "_physics_process" },
			{ "输入", "_input" },
			{ "未处理输入", "_unhandled_input" },
			{ "进入树", "_enter_tree" },
			{ "退出树", "_exit_tree" },
			{ "绘制", "_draw" },
		};
		for (const E &e : lc) {
			lifecycle[u(e.zh)] = e.gd;
		}
	}
};

const Vocabulary &vocab() {
	static const Vocabulary v;
	return v;
}

// ---- Line translation -------------------------------------------------------

struct State {
	bool in_triple = false; // inside a """ ... """ block spanning lines
	char32_t triple_quote = U'"';
};

// Counts non-overlapping triple quotes of kind p_q in p_line.
int count_triple(const U32 &p_line, char32_t p_q) {
	int n = 0;
	for (size_t i = 0; i + 2 < p_line.size(); i++) {
		if (p_line[i] == p_q && p_line[i + 1] == p_q && p_line[i + 2] == p_q) {
			n++;
			i += 2;
		}
	}
	return n;
}

// Index of the last (non-overlapping) triple quote of kind p_q, or npos.
size_t last_triple(const U32 &p_line, char32_t p_q) {
	size_t last = U32::npos;
	for (size_t i = 0; i + 2 < p_line.size(); i++) {
		if (p_line[i] == p_q && p_line[i + 1] == p_q && p_line[i + 2] == p_q) {
			last = i;
			i += 2;
		}
	}
	return last;
}

U32 translate_line(const U32 &p_line, int p_line_no, State &r_state, std::vector<std::string> &r_warnings) {
	// Lines inside a triple-quoted block are copied verbatim.
	if (r_state.in_triple) {
		if (count_triple(p_line, r_state.triple_quote) % 2 == 1) {
			r_state.in_triple = false;
		}
		return p_line;
	}
	const char32_t quotes[2] = { U'"', U'\'' };
	for (char32_t q : quotes) {
		if (count_triple(p_line, q) % 2 == 1) {
			// Opens a block that continues on the following lines: translate what comes before
			// the opening quotes, copy the rest verbatim.
			size_t opener = last_triple(p_line, q);
			State fresh;
			U32 head = translate_line(p_line.substr(0, opener), p_line_no, fresh, r_warnings);
			r_state.in_triple = true;
			r_state.triple_quote = q;
			return head + p_line.substr(opener);
		}
	}

	U32 out;
	size_t i = 0;
	const size_t n = p_line.size();

	// Indentation: ideographic spaces (U+3000) become tabs.
	while (i < n && (p_line[i] == ' ' || p_line[i] == '\t' || p_line[i] == 0x3000)) {
		out.push_back(p_line[i] == 0x3000 ? U'\t' : p_line[i]);
		i++;
	}

	bool prev_was_func = false;
	bool saw_space_since_word = true;

	while (i < n) {
		char32_t c = p_line[i];

		// Comments run to the end of the line.
		if (c == '#' || c == 0xFF03) {
			out.push_back('#');
			i++;
			out.append(p_line, i, U32::npos);
			return out;
		}

		// Strings. Curly quotes are accepted as delimiters and normalised to ASCII.
		if (c == '"' || c == '\'' || c == 0x201C || c == 0x2018 || c == 0x300C) {
			char32_t open_ascii = (c == '"' || c == 0x201C || c == 0x300C) ? U'"' : U'\'';
			char32_t close_a = c == 0x201C ? 0x201D : (c == 0x2018 ? 0x2019 : (c == 0x300C ? 0x300D : c));
			out.push_back(open_ascii);
			i++;
			bool closed = false;
			while (i < n) {
				char32_t d = p_line[i];
				if (d == '\\' && i + 1 < n) {
					out.push_back(d);
					out.push_back(p_line[i + 1]);
					i += 2;
					continue;
				}
				// A curly opener may also be closed by the plain ASCII quote (sloppy IME input).
				if (d == close_a || (close_a != c && d == open_ascii)) {
					out.push_back(open_ascii);
					i++;
					closed = true;
					break;
				}
				out.push_back(d);
				i++;
			}
			if (!closed) {
				r_warnings.push_back("line " + std::to_string(p_line_no) + ": unterminated string");
			}
			prev_was_func = false;
			saw_space_since_word = false;
			continue;
		}

		c = fold_fullwidth(c);

		// Words: identifiers and keywords.
		if (is_ident(c)) {
			size_t j = i;
			U32 word;
			while (j < n && is_ident(fold_fullwidth(p_line[j]))) {
				word.push_back(fold_fullwidth(p_line[j]));
				j++;
			}
			const Vocabulary &v = vocab();
			U32 emitted = word;
			bool is_func_kw = false;
			if (prev_was_func) {
				auto lc = v.lifecycle.find(word);
				if (lc != v.lifecycle.end()) {
					emitted = u(lc->second.c_str());
				}
			} else {
				auto kw = v.keywords.find(word);
				if (kw != v.keywords.end()) {
					emitted = u(kw->second.c_str());
					is_func_kw = kw->second == "func";
				}
			}
			// Keep words from fusing with the previous one, e.g. "）" is gone but "x" + "如果".
			if (!out.empty() && is_ident(out.back()) && !saw_space_since_word) {
				out.push_back(' ');
			}
			out += emitted;
			prev_was_func = is_func_kw;
			saw_space_since_word = false;
			i = j;
			continue;
		}

		// Whitespace
		if (c == ' ' || c == '\t' || c == 0x3000) {
			out.push_back(c == 0x3000 ? U' ' : c);
			saw_space_since_word = true;
			i++;
			continue;
		}

		// Punctuation
		if (const char *m = map_punct(p_line[i])) {
			out += u(m);
		} else {
			out.push_back(c);
		}
		prev_was_func = false;
		saw_space_since_word = false;
		i++;
	}
	return out;
}

} // namespace

Result transpile(const std::string &p_utf8_source) {
	Result result;
	std::string src = p_utf8_source;
	// Strip a UTF-8 BOM.
	if (src.size() >= 3 && (unsigned char)src[0] == 0xEF && (unsigned char)src[1] == 0xBB && (unsigned char)src[2] == 0xBF) {
		src.erase(0, 3);
	}

	State state;
	std::string out;
	size_t pos = 0;
	int line_no = 1;
	while (pos <= src.size()) {
		size_t nl = src.find('\n', pos);
		std::string line = src.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		U32 t = translate_line(decode(line), line_no, state, result.warnings);
		out += encode(t);
		if (nl == std::string::npos) {
			break;
		}
		out += '\n';
		pos = nl + 1;
		line_no++;
	}
	if (state.in_triple) {
		result.warnings.push_back("line " + std::to_string(line_no) + ": unterminated triple-quoted string");
	}
	if (!out.empty() && out.back() != '\n') {
		out += '\n';
	}
	out += GENERATED_MARKER;
	out += '\n';
	result.code = out;
	return result;
}

} // namespace zhscript
