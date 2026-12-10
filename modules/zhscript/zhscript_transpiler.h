/**************************************************************************/
/*  zhscript_transpiler.h                                                 */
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

#include <string>
#include <vector>

// ZhScript ("中文脚本"): a Chinese-keyword surface syntax for GDScript.
//
// A .zs file is transpiled to a .gd file line by line (the line structure is
// preserved, so GDScript error line numbers match the .zs source). The result
// runs on every platform GDScript runs on, including Android.
//
// This translation unit has no engine dependencies on purpose, so it can be
// unit-tested with a plain C++ compiler.
namespace zhscript {

struct Result {
	std::string code; // GDScript source (UTF-8).
	std::vector<std::string> warnings; // "line N: ..." diagnostics. Never fatal.
};

// Transpiles ZhScript source (UTF-8) to GDScript source (UTF-8).
Result transpile(const std::string &p_utf8_source);

// Last line of every generated .gd file. It comes after all translated lines, so
// it does not disturb the 1:1 line mapping, and lets tools tell generated files
// from hand-written ones before overwriting them.
extern const char *const GENERATED_MARKER;

} // namespace zhscript
