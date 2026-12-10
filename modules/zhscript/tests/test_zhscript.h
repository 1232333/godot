/**************************************************************************/
/*  test_zhscript.h                                                       */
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

#include "../zhscript_transpiler.h"

#include "tests/test_macros.h"

namespace TestZhScript {

static String zs_to_gd(const String &p_src) {
	const CharString utf8 = p_src.utf8();
	const zhscript::Result r = zhscript::transpile(std::string(utf8.get_data(), utf8.length()));
	return String::utf8(r.code.c_str());
}

TEST_CASE("[ZhScript] Keywords and lifecycle names") {
	const String gd = zs_to_gd(U"继承 节点2D\n函数 准备好():\n\t如果 真：\n\t\t打印(\"你好\")\n");
	CHECK(gd.begins_with("extends Node2D\nfunc _ready():\n\tif true:\n\t\tprint(\"你好\")\n"));
}

TEST_CASE("[ZhScript] Strings and comments are not translated") {
	const String gd = zs_to_gd(U"打印(\"如果 真：\") # 如果\n");
	CHECK(gd.begins_with("print(\"如果 真：\") # 如果\n"));
}

TEST_CASE("[ZhScript] Output is marked as generated and keeps the line count") {
	const String gd = zs_to_gd(U"\n\n通过\n");
	CHECK(gd.begins_with("\n\npass\n"));
	CHECK(gd.contains(String::utf8(zhscript::GENERATED_MARKER)));
}

} // namespace TestZhScript
