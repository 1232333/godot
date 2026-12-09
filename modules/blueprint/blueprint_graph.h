/**************************************************************************/
/*  blueprint_graph.h                                                     */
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

#include "core/io/resource.h"
#include "core/templates/hash_map.h"
#include "core/templates/vector.h"

// A Blueprint-style node graph (white execution wires + typed data wires).
// It is edited with GraphEdit and compiled to GDScript, so it runs on every
// platform Godot supports (including Android) without a new VM.
class BlueprintGraph : public Resource {
	GDCLASS(BlueprintGraph, Resource);

public:
	struct NodeTypeInfo {
		String type;
		String category;
		bool exec_in = false;
		int exec_outs = 0;
		int data_ins = 0;
		int data_outs = 0;
	};

private:
	struct Node {
		String type;
		Vector2 position;
		Dictionary props;
	};
	struct ExecConn {
		int from = 0;
		int from_port = 0;
		int to = 0;
	};
	struct DataConn {
		int from = 0;
		int from_port = 0;
		int to = 0;
		int to_port = 0;
	};

	HashMap<int, Node> nodes;
	Vector<ExecConn> exec_conns;
	Vector<DataConn> data_conns;
	Dictionary variables; // name -> default value expression (String)
	String base_type = "Node";
	int next_id = 1;

	static bool _get_type_info(const String &p_type, NodeTypeInfo &r_info);
	int _find_exec_target(int p_from, int p_port) const;
	String _input_expr(int p_node, int p_port, int p_depth) const;
	String _output_expr(int p_node, int p_port, int p_depth) const;
	void _emit_chain(int p_start, int p_indent, String &r_out, int &r_budget) const;
	String _emit_function(int p_event_node, const String &p_signature) const;

	static String _ident(const String &p_name);
	static String _one_line(const String &p_text);

	Array _get_nodes_array() const;
	void _set_nodes_array(const Array &p_nodes);
	Array _get_connections_array() const;
	void _set_connections_array(const Array &p_conns);

protected:
	static void _bind_methods();

public:
	static Vector<String> get_node_types();
	static bool get_node_type_info(const String &p_type, NodeTypeInfo &r_info);
	// Number of data input pins for this concrete node (call nodes are variadic).
	int get_node_data_inputs(int p_id) const;

	int add_node(const String &p_type, const Vector2 &p_position = Vector2());
	void remove_node(int p_id);
	bool has_node(int p_id) const;
	Vector<int> get_node_ids() const;
	String get_node_type(int p_id) const;
	void set_node_position(int p_id, const Vector2 &p_position);
	Vector2 get_node_position(int p_id) const;
	void set_node_property(int p_id, const String &p_key, const Variant &p_value);
	Variant get_node_property(int p_id, const String &p_key, const Variant &p_default = Variant()) const;

	Error connect_exec(int p_from, int p_from_port, int p_to);
	void disconnect_exec(int p_from, int p_from_port, int p_to);
	Error connect_data(int p_from, int p_from_port, int p_to, int p_to_port);
	void disconnect_data(int p_from, int p_from_port, int p_to, int p_to_port);
	bool is_exec_connected(int p_from, int p_from_port, int p_to) const;
	bool is_data_connected(int p_from, int p_from_port, int p_to, int p_to_port) const;

	void set_variables(const Dictionary &p_variables);
	Dictionary get_variables() const;
	void set_base_type(const String &p_type);
	String get_base_type() const;

	String generate_gdscript() const;

	BlueprintGraph() {}
};
