/**************************************************************************/
/*  test_blueprint_graph.h                                                */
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

#include "../blueprint_graph.h"

#include "tests/test_macros.h"

namespace TestBlueprintGraph {

TEST_CASE("[BlueprintGraph] Empty graph compiles to nothing but the header") {
	Ref<BlueprintGraph> g;
	g.instantiate();
	String src = g->generate_gdscript();
	CHECK(src.begins_with("# Generated from a Blueprint graph"));
	CHECK(src.contains("extends Node"));
	CHECK_FALSE(src.contains("func "));
}

TEST_CASE("[BlueprintGraph] Ready -> print") {
	Ref<BlueprintGraph> g;
	g.instantiate();
	int ready = g->add_node("event_ready");
	int pr = g->add_node("print");
	int lit = g->add_node("literal");
	g->set_node_property(lit, "value", "\"hi\"");
	CHECK(g->connect_exec(ready, 0, pr) == OK);
	CHECK(g->connect_data(lit, 0, pr, 0) == OK);
	String src = g->generate_gdscript();
	CHECK(src.contains("func _ready():\n\tprint(\"hi\")\n"));
}

TEST_CASE("[BlueprintGraph] Branch, math and compare") {
	Ref<BlueprintGraph> g;
	g.instantiate();
	int ev = g->add_node("event_process");
	int br = g->add_node("branch");
	int cmp = g->add_node("compare");
	int a = g->add_node("literal");
	int b = g->add_node("literal");
	int pt = g->add_node("print");
	int pf = g->add_node("print");
	g->set_node_property(a, "value", "1");
	g->set_node_property(b, "value", "2");
	g->set_node_property(cmp, "op", "<");
	g->set_node_property(pt, "default_0", "\"yes\"");
	g->set_node_property(pf, "default_0", "\"no\"");
	g->connect_exec(ev, 0, br);
	g->connect_exec(br, 0, pt);
	g->connect_exec(br, 1, pf);
	g->connect_data(a, 0, cmp, 0);
	g->connect_data(b, 0, cmp, 1);
	g->connect_data(cmp, 0, br, 0);
	String src = g->generate_gdscript();
	CHECK(src.contains("func _process(delta):"));
	CHECK(src.contains("\tif (1 < 2):\n\t\tprint(\"yes\")\n\telse:\n\t\tprint(\"no\")\n"));
}

TEST_CASE("[BlueprintGraph] Variables, loop and call") {
	Ref<BlueprintGraph> g;
	g.instantiate();
	Dictionary vars;
	vars["score"] = "0";
	g->set_variables(vars);
	int ev = g->add_node("event_ready");
	int loop = g->add_node("for_loop");
	int set = g->add_node("set_var");
	int get = g->add_node("get_var");
	int add = g->add_node("math");
	int idx_lit = g->add_node("literal");
	g->set_node_property(loop, "default_0", "3");
	g->set_node_property(set, "name", "score");
	g->set_node_property(get, "name", "score");
	g->set_node_property(add, "op", "+");
	g->set_node_property(idx_lit, "value", "1");
	g->connect_exec(ev, 0, loop);
	g->connect_exec(loop, 0, set);
	g->connect_data(get, 0, add, 0);
	g->connect_data(idx_lit, 0, add, 1);
	g->connect_data(add, 0, set, 0);
	String src = g->generate_gdscript();
	CHECK(src.contains("var score = 0\n"));
	CHECK(src.contains("for i_" + itos(loop) + " in range(3):\n\t\tscore = (score + 1)\n"));
}

TEST_CASE("[BlueprintGraph] Wiring rules") {
	Ref<BlueprintGraph> g;
	g.instantiate();
	int ev = g->add_node("event_ready");
	int p1 = g->add_node("print");
	int p2 = g->add_node("print");
	ERR_PRINT_OFF;
	CHECK(g->connect_exec(ev, 0, ev) != OK); // No self wire.
	CHECK(g->connect_exec(ev, 5, p1) != OK); // Bad port.
	CHECK(g->add_node("no_such_type") == -1);
	ERR_PRINT_ON;
	g->connect_exec(ev, 0, p1);
	g->connect_exec(ev, 0, p2); // Replaces the old wire.
	CHECK_FALSE(g->is_exec_connected(ev, 0, p1));
	CHECK(g->is_exec_connected(ev, 0, p2));
	g->remove_node(p2);
	CHECK_FALSE(g->is_exec_connected(ev, 0, p2));
}

TEST_CASE("[BlueprintGraph] Expressions cannot inject extra lines or bad operators") {
	Ref<BlueprintGraph> g;
	g.instantiate();
	int ev = g->add_node("event_ready");
	int pr = g->add_node("print");
	int m = g->add_node("math");
	int a = g->add_node("literal");
	g->set_node_property(a, "value", "1\nOS.kill()");
	g->set_node_property(m, "op", "; evil ;");
	g->connect_exec(ev, 0, pr);
	g->connect_data(a, 0, m, 0);
	g->connect_data(m, 0, pr, 0);
	String src = g->generate_gdscript();
	CHECK_FALSE(src.contains("\nOS.kill()"));
	CHECK_FALSE(src.contains("evil"));
}

TEST_CASE("[BlueprintGraph] Data cycles and exec cycles terminate") {
	Ref<BlueprintGraph> g;
	g.instantiate();
	int ev = g->add_node("event_ready");
	int p1 = g->add_node("print");
	int p2 = g->add_node("print");
	g->connect_exec(ev, 0, p1);
	g->connect_exec(p1, 0, p2);
	g->connect_exec(p2, 0, p1);
	int m1 = g->add_node("math");
	int m2 = g->add_node("math");
	g->connect_data(m1, 0, m2, 0);
	g->connect_data(m2, 0, m1, 0);
	g->connect_data(m1, 0, p1, 0);
	String src = g->generate_gdscript();
	CHECK(src.contains("execution cycle detected"));
}

TEST_CASE("[BlueprintGraph] Property round trip") {
	Ref<BlueprintGraph> g;
	g.instantiate();
	int ev = g->add_node("event_ready");
	int pr = g->add_node("print");
	g->connect_exec(ev, 0, pr);
	g->set_node_property(pr, "default_0", "5");
	Ref<BlueprintGraph> h;
	h.instantiate();
	h->set("nodes", g->get("nodes"));
	h->set("connections", g->get("connections"));
	CHECK(h->get_node_ids().size() == 2);
	CHECK(h->is_exec_connected(ev, 0, pr));
	CHECK(h->generate_gdscript() == g->generate_gdscript());
}

} // namespace TestBlueprintGraph
