/**************************************************************************/
/*  blueprint_graph.cpp                                                   */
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

#include "blueprint_graph.h"

#include "core/object/class_db.h"
#include "core/templates/hash_set.h"

// ---------------------------------------------------------------------------
// Node type table. Nodes are data-driven (one table row instead of one C++
// class per node) so new node kinds are cheap to add.
// ---------------------------------------------------------------------------

struct BlueprintTypeRow {
	const char *type;
	const char *category;
	bool exec_in;
	int exec_outs;
	int data_ins;
	int data_outs;
};

static const BlueprintTypeRow blueprint_types[] = {
	// Events: entry points, become GDScript functions.
	{ "event_ready", "Event", false, 1, 0, 0 },
	{ "event_process", "Event", false, 1, 0, 1 }, // out0 = delta
	{ "event_physics_process", "Event", false, 1, 0, 1 }, // out0 = delta
	// Flow control.
	{ "branch", "Flow", true, 2, 1, 0 }, // exec out0 = true, out1 = false
	{ "for_loop", "Flow", true, 2, 1, 1 }, // exec out0 = body, out1 = completed; data out0 = index
	// Actions.
	{ "print", "Action", true, 1, 1, 0 },
	{ "set_var", "Variable", true, 1, 1, 0 },
	{ "call", "Action", true, 1, 0, 0 }, // data inputs = props.arg_count
	// Pure data nodes.
	{ "get_var", "Variable", false, 0, 0, 1 },
	{ "literal", "Data", false, 0, 0, 1 },
	{ "math", "Math", false, 0, 2, 1 },
	{ "compare", "Math", false, 0, 2, 1 },
	{ nullptr, nullptr, false, 0, 0, 0 }
};

bool BlueprintGraph::_get_type_info(const String &p_type, NodeTypeInfo &r_info) {
	for (const BlueprintTypeRow *row = blueprint_types; row->type != nullptr; row++) {
		if (p_type == row->type) {
			r_info.type = row->type;
			r_info.category = row->category;
			r_info.exec_in = row->exec_in;
			r_info.exec_outs = row->exec_outs;
			r_info.data_ins = row->data_ins;
			r_info.data_outs = row->data_outs;
			return true;
		}
	}
	return false;
}

bool BlueprintGraph::get_node_type_info(const String &p_type, NodeTypeInfo &r_info) {
	return _get_type_info(p_type, r_info);
}

Vector<String> BlueprintGraph::get_node_types() {
	Vector<String> types;
	for (const BlueprintTypeRow *row = blueprint_types; row->type != nullptr; row++) {
		types.push_back(row->type);
	}
	return types;
}

// ---------------------------------------------------------------------------
// Graph editing.
// ---------------------------------------------------------------------------

int BlueprintGraph::add_node(const String &p_type, const Vector2 &p_position) {
	NodeTypeInfo info;
	ERR_FAIL_COND_V_MSG(!_get_type_info(p_type, info), -1, vformat("Unknown blueprint node type '%s'.", p_type));
	int id = next_id++;
	Node node;
	node.type = p_type;
	node.position = p_position;
	nodes.insert(id, node);
	emit_changed();
	return id;
}

void BlueprintGraph::remove_node(int p_id) {
	ERR_FAIL_COND(!nodes.has(p_id));
	nodes.erase(p_id);
	for (int i = exec_conns.size() - 1; i >= 0; i--) {
		if (exec_conns[i].from == p_id || exec_conns[i].to == p_id) {
			exec_conns.remove_at(i);
		}
	}
	for (int i = data_conns.size() - 1; i >= 0; i--) {
		if (data_conns[i].from == p_id || data_conns[i].to == p_id) {
			data_conns.remove_at(i);
		}
	}
	emit_changed();
}

bool BlueprintGraph::has_node(int p_id) const {
	return nodes.has(p_id);
}

Vector<int> BlueprintGraph::get_node_ids() const {
	Vector<int> ids;
	for (const KeyValue<int, Node> &E : nodes) {
		ids.push_back(E.key);
	}
	ids.sort();
	return ids;
}

String BlueprintGraph::get_node_type(int p_id) const {
	const Node *n = nodes.getptr(p_id);
	ERR_FAIL_NULL_V(n, String());
	return n->type;
}

void BlueprintGraph::set_node_position(int p_id, const Vector2 &p_position) {
	Node *n = nodes.getptr(p_id);
	ERR_FAIL_NULL(n);
	n->position = p_position;
	emit_changed();
}

Vector2 BlueprintGraph::get_node_position(int p_id) const {
	const Node *n = nodes.getptr(p_id);
	ERR_FAIL_NULL_V(n, Vector2());
	return n->position;
}

void BlueprintGraph::set_node_property(int p_id, const String &p_key, const Variant &p_value) {
	Node *n = nodes.getptr(p_id);
	ERR_FAIL_NULL(n);
	n->props[p_key] = p_value;
	emit_changed();
}

Variant BlueprintGraph::get_node_property(int p_id, const String &p_key, const Variant &p_default) const {
	const Node *n = nodes.getptr(p_id);
	ERR_FAIL_NULL_V(n, p_default);
	return n->props.get(p_key, p_default);
}

int BlueprintGraph::get_node_data_inputs(int p_id) const {
	const Node *n = nodes.getptr(p_id);
	ERR_FAIL_NULL_V(n, 0);
	NodeTypeInfo info;
	ERR_FAIL_COND_V(!_get_type_info(n->type, info), 0);
	if (n->type == "call") {
		return MAX(0, (int)n->props.get("arg_count", 0));
	}
	return info.data_ins;
}

Error BlueprintGraph::connect_exec(int p_from, int p_from_port, int p_to) {
	ERR_FAIL_COND_V(!nodes.has(p_from) || !nodes.has(p_to), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_from == p_to, ERR_INVALID_PARAMETER);
	NodeTypeInfo from_info, to_info;
	ERR_FAIL_COND_V(!_get_type_info(nodes[p_from].type, from_info), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(!_get_type_info(nodes[p_to].type, to_info), ERR_INVALID_PARAMETER);
	ERR_FAIL_INDEX_V(p_from_port, from_info.exec_outs, ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V_MSG(!to_info.exec_in, ERR_INVALID_PARAMETER, "Target node has no execution input.");
	// An execution output feeds exactly one node (like Unreal): replace old wire.
	for (int i = exec_conns.size() - 1; i >= 0; i--) {
		if (exec_conns[i].from == p_from && exec_conns[i].from_port == p_from_port) {
			exec_conns.remove_at(i);
		}
	}
	ExecConn c;
	c.from = p_from;
	c.from_port = p_from_port;
	c.to = p_to;
	exec_conns.push_back(c);
	emit_changed();
	return OK;
}

void BlueprintGraph::disconnect_exec(int p_from, int p_from_port, int p_to) {
	for (int i = 0; i < exec_conns.size(); i++) {
		const ExecConn &c = exec_conns[i];
		if (c.from == p_from && c.from_port == p_from_port && c.to == p_to) {
			exec_conns.remove_at(i);
			emit_changed();
			return;
		}
	}
}

Error BlueprintGraph::connect_data(int p_from, int p_from_port, int p_to, int p_to_port) {
	ERR_FAIL_COND_V(!nodes.has(p_from) || !nodes.has(p_to), ERR_INVALID_PARAMETER);
	ERR_FAIL_COND_V(p_from == p_to, ERR_INVALID_PARAMETER);
	NodeTypeInfo from_info;
	ERR_FAIL_COND_V(!_get_type_info(nodes[p_from].type, from_info), ERR_INVALID_PARAMETER);
	ERR_FAIL_INDEX_V(p_from_port, from_info.data_outs, ERR_INVALID_PARAMETER);
	ERR_FAIL_INDEX_V(p_to_port, get_node_data_inputs(p_to), ERR_INVALID_PARAMETER);
	// A data input takes exactly one wire.
	for (int i = data_conns.size() - 1; i >= 0; i--) {
		if (data_conns[i].to == p_to && data_conns[i].to_port == p_to_port) {
			data_conns.remove_at(i);
		}
	}
	DataConn c;
	c.from = p_from;
	c.from_port = p_from_port;
	c.to = p_to;
	c.to_port = p_to_port;
	data_conns.push_back(c);
	emit_changed();
	return OK;
}

void BlueprintGraph::disconnect_data(int p_from, int p_from_port, int p_to, int p_to_port) {
	for (int i = 0; i < data_conns.size(); i++) {
		const DataConn &c = data_conns[i];
		if (c.from == p_from && c.from_port == p_from_port && c.to == p_to && c.to_port == p_to_port) {
			data_conns.remove_at(i);
			emit_changed();
			return;
		}
	}
}

bool BlueprintGraph::is_exec_connected(int p_from, int p_from_port, int p_to) const {
	for (const ExecConn &c : exec_conns) {
		if (c.from == p_from && c.from_port == p_from_port && c.to == p_to) {
			return true;
		}
	}
	return false;
}

bool BlueprintGraph::is_data_connected(int p_from, int p_from_port, int p_to, int p_to_port) const {
	for (const DataConn &c : data_conns) {
		if (c.from == p_from && c.from_port == p_from_port && c.to == p_to && c.to_port == p_to_port) {
			return true;
		}
	}
	return false;
}

void BlueprintGraph::set_variables(const Dictionary &p_variables) {
	variables = p_variables;
	emit_changed();
}

Dictionary BlueprintGraph::get_variables() const {
	return variables;
}

void BlueprintGraph::set_base_type(const String &p_type) {
	base_type = p_type;
	emit_changed();
}

String BlueprintGraph::get_base_type() const {
	return base_type;
}

// ---------------------------------------------------------------------------
// Compiler: Blueprint graph -> GDScript source.
// ---------------------------------------------------------------------------

String BlueprintGraph::_ident(const String &p_name) {
	if (p_name.is_valid_ascii_identifier()) {
		return p_name;
	}
	return "_invalid_name";
}

String BlueprintGraph::_one_line(const String &p_text) {
	// User supplied expressions must not be able to inject extra lines.
	return p_text.replace("\r", " ").replace("\n", " ");
}

int BlueprintGraph::_find_exec_target(int p_from, int p_port) const {
	for (const ExecConn &c : exec_conns) {
		if (c.from == p_from && c.from_port == p_port) {
			return c.to;
		}
	}
	return -1;
}

String BlueprintGraph::_input_expr(int p_node, int p_port, int p_depth) const {
	for (const DataConn &c : data_conns) {
		if (c.to == p_node && c.to_port == p_port) {
			return _output_expr(c.from, c.from_port, p_depth + 1);
		}
	}
	// Unconnected input: use the inline default stored on the node.
	const Node *n = nodes.getptr(p_node);
	if (n) {
		String key = "default_" + itos(p_port);
		if (n->props.has(key)) {
			return _one_line(String(n->props[key]));
		}
	}
	return "null";
}

String BlueprintGraph::_output_expr(int p_node, int p_port, int p_depth) const {
	if (p_depth > 64) {
		return "null"; // Data cycle or absurdly deep expression.
	}
	const Node *n = nodes.getptr(p_node);
	if (!n) {
		return "null";
	}
	const String &t = n->type;
	if (t == "literal") {
		return _one_line(String(n->props.get("value", "0")));
	}
	if (t == "get_var") {
		return _ident(String(n->props.get("name", "")));
	}
	if (t == "event_process" || t == "event_physics_process") {
		return "delta";
	}
	if (t == "for_loop") {
		return "i_" + itos(p_node);
	}
	if (t == "math" || t == "compare") {
		static const char *math_ops[] = { "+", "-", "*", "/", "%", nullptr };
		static const char *cmp_ops[] = { "==", "!=", "<", "<=", ">", ">=", "and", "or", nullptr };
		const char **allowed = (t == "math") ? math_ops : cmp_ops;
		String op = String(n->props.get("op", allowed[0]));
		bool ok = false;
		for (const char **o = allowed; *o != nullptr; o++) {
			if (op == *o) {
				ok = true;
			}
		}
		if (!ok) {
			op = allowed[0];
		}
		return "(" + _input_expr(p_node, 0, p_depth) + " " + op + " " + _input_expr(p_node, 1, p_depth) + ")";
	}
	return "null";
}

void BlueprintGraph::_emit_chain(int p_start, int p_indent, String &r_out, int &r_budget) const {
	String pad = String("\t").repeat(p_indent);
	int cur = p_start;
	HashSet<int> seen;
	while (cur != -1) {
		if (seen.has(cur) || --r_budget < 0) {
			r_out += pad + "push_error(\"Blueprint: execution cycle detected, compilation stopped\")\n";
			return;
		}
		seen.insert(cur);
		const Node *n = nodes.getptr(cur);
		if (!n) {
			return;
		}
		const String &t = n->type;
		int next = _find_exec_target(cur, 0);

		if (t == "print") {
			r_out += pad + "print(" + _input_expr(cur, 0, 0) + ")\n";
		} else if (t == "set_var") {
			r_out += pad + _ident(String(n->props.get("name", ""))) + " = " + _input_expr(cur, 0, 0) + "\n";
		} else if (t == "call") {
			String args;
			int count = get_node_data_inputs(cur);
			for (int i = 0; i < count; i++) {
				if (i > 0) {
					args += ", ";
				}
				args += _input_expr(cur, i, 0);
			}
			r_out += pad + _ident(String(n->props.get("method", ""))) + "(" + args + ")\n";
		} else if (t == "branch") {
			r_out += pad + "if " + _input_expr(cur, 0, 0) + ":\n";
			int body = _find_exec_target(cur, 0);
			int before = r_out.length();
			if (body != -1) {
				_emit_chain(body, p_indent + 1, r_out, r_budget);
			}
			if (r_out.length() == before) {
				r_out += pad + "\tpass\n";
			}
			int other = _find_exec_target(cur, 1);
			if (other != -1) {
				r_out += pad + "else:\n";
				_emit_chain(other, p_indent + 1, r_out, r_budget);
			}
			return; // Both branches are terminal in this simple model.
		} else if (t == "for_loop") {
			String var = "i_" + itos(cur);
			r_out += pad + "for " + var + " in range(" + _input_expr(cur, 0, 0) + "):\n";
			int body = _find_exec_target(cur, 0);
			int before = r_out.length();
			if (body != -1) {
				_emit_chain(body, p_indent + 1, r_out, r_budget);
			}
			if (r_out.length() == before) {
				r_out += pad + "\tpass\n";
			}
			next = _find_exec_target(cur, 1); // "completed" continues after the loop.
		}
		cur = next;
	}
}

String BlueprintGraph::_emit_function(int p_event_node, const String &p_signature) const {
	String body;
	int budget = 10000;
	int first = _find_exec_target(p_event_node, 0);
	if (first != -1) {
		_emit_chain(first, 1, body, budget);
	}
	if (body.is_empty()) {
		body = "\tpass\n";
	}
	return p_signature + ":\n" + body + "\n";
}

String BlueprintGraph::generate_gdscript() const {
	String out;
	out += "# Generated from a Blueprint graph. Do not edit by hand.\n";
	out += "extends " + (base_type.is_valid_ascii_identifier() ? base_type : String("Node")) + "\n\n";

	Array var_names = variables.keys();
	var_names.sort();
	for (int i = 0; i < var_names.size(); i++) {
		String name = var_names[i];
		out += "var " + _ident(name) + " = " + _one_line(String(variables[name])) + "\n";
	}
	if (!var_names.is_empty()) {
		out += "\n";
	}

	for (int id : get_node_ids()) {
		const String &t = nodes[id].type;
		if (t == "event_ready") {
			out += _emit_function(id, "func _ready()");
		} else if (t == "event_process") {
			out += _emit_function(id, "func _process(delta)");
		} else if (t == "event_physics_process") {
			out += _emit_function(id, "func _physics_process(delta)");
		}
	}
	return out;
}

// ---------------------------------------------------------------------------
// Serialization (stored as plain Arrays/Dictionaries, so .tres stays readable).
// ---------------------------------------------------------------------------

Array BlueprintGraph::_get_nodes_array() const {
	Array arr;
	for (int id : get_node_ids()) {
		const Node &n = nodes[id];
		Dictionary d;
		d["id"] = id;
		d["type"] = n.type;
		d["position"] = n.position;
		d["props"] = n.props;
		arr.push_back(d);
	}
	return arr;
}

void BlueprintGraph::_set_nodes_array(const Array &p_nodes) {
	nodes.clear();
	next_id = 1;
	for (int i = 0; i < p_nodes.size(); i++) {
		Dictionary d = p_nodes[i];
		Node n;
		n.type = d.get("type", "");
		n.position = d.get("position", Vector2());
		n.props = d.get("props", Dictionary());
		int id = d.get("id", 0);
		nodes.insert(id, n);
		next_id = MAX(next_id, id + 1);
	}
}

Array BlueprintGraph::_get_connections_array() const {
	Array arr;
	for (const ExecConn &c : exec_conns) {
		Dictionary d;
		d["kind"] = "exec";
		d["from"] = c.from;
		d["from_port"] = c.from_port;
		d["to"] = c.to;
		arr.push_back(d);
	}
	for (const DataConn &c : data_conns) {
		Dictionary d;
		d["kind"] = "data";
		d["from"] = c.from;
		d["from_port"] = c.from_port;
		d["to"] = c.to;
		d["to_port"] = c.to_port;
		arr.push_back(d);
	}
	return arr;
}

void BlueprintGraph::_set_connections_array(const Array &p_conns) {
	exec_conns.clear();
	data_conns.clear();
	for (int i = 0; i < p_conns.size(); i++) {
		Dictionary d = p_conns[i];
		if (String(d.get("kind", "")) == "exec") {
			ExecConn c;
			c.from = d.get("from", 0);
			c.from_port = d.get("from_port", 0);
			c.to = d.get("to", 0);
			exec_conns.push_back(c);
		} else {
			DataConn c;
			c.from = d.get("from", 0);
			c.from_port = d.get("from_port", 0);
			c.to = d.get("to", 0);
			c.to_port = d.get("to_port", 0);
			data_conns.push_back(c);
		}
	}
}

void BlueprintGraph::_bind_methods() {
	ClassDB::bind_static_method("BlueprintGraph", D_METHOD("get_node_types"), &BlueprintGraph::get_node_types);

	ClassDB::bind_method(D_METHOD("add_node", "type", "position"), &BlueprintGraph::add_node, DEFVAL(Vector2()));
	ClassDB::bind_method(D_METHOD("remove_node", "id"), &BlueprintGraph::remove_node);
	ClassDB::bind_method(D_METHOD("has_node", "id"), &BlueprintGraph::has_node);
	ClassDB::bind_method(D_METHOD("get_node_ids"), &BlueprintGraph::get_node_ids);
	ClassDB::bind_method(D_METHOD("get_node_type", "id"), &BlueprintGraph::get_node_type);
	ClassDB::bind_method(D_METHOD("set_node_position", "id", "position"), &BlueprintGraph::set_node_position);
	ClassDB::bind_method(D_METHOD("get_node_position", "id"), &BlueprintGraph::get_node_position);
	ClassDB::bind_method(D_METHOD("set_node_property", "id", "key", "value"), &BlueprintGraph::set_node_property);
	ClassDB::bind_method(D_METHOD("get_node_property", "id", "key", "default"), &BlueprintGraph::get_node_property, DEFVAL(Variant()));

	ClassDB::bind_method(D_METHOD("connect_exec", "from", "from_port", "to"), &BlueprintGraph::connect_exec);
	ClassDB::bind_method(D_METHOD("disconnect_exec", "from", "from_port", "to"), &BlueprintGraph::disconnect_exec);
	ClassDB::bind_method(D_METHOD("connect_data", "from", "from_port", "to", "to_port"), &BlueprintGraph::connect_data);
	ClassDB::bind_method(D_METHOD("disconnect_data", "from", "from_port", "to", "to_port"), &BlueprintGraph::disconnect_data);
	ClassDB::bind_method(D_METHOD("is_exec_connected", "from", "from_port", "to"), &BlueprintGraph::is_exec_connected);
	ClassDB::bind_method(D_METHOD("is_data_connected", "from", "from_port", "to", "to_port"), &BlueprintGraph::is_data_connected);

	ClassDB::bind_method(D_METHOD("set_variables", "variables"), &BlueprintGraph::set_variables);
	ClassDB::bind_method(D_METHOD("get_variables"), &BlueprintGraph::get_variables);
	ClassDB::bind_method(D_METHOD("set_base_type", "type"), &BlueprintGraph::set_base_type);
	ClassDB::bind_method(D_METHOD("get_base_type"), &BlueprintGraph::get_base_type);
	ClassDB::bind_method(D_METHOD("generate_gdscript"), &BlueprintGraph::generate_gdscript);

	ClassDB::bind_method(D_METHOD("_set_nodes_array", "nodes"), &BlueprintGraph::_set_nodes_array);
	ClassDB::bind_method(D_METHOD("_get_nodes_array"), &BlueprintGraph::_get_nodes_array);
	ClassDB::bind_method(D_METHOD("_set_connections_array", "connections"), &BlueprintGraph::_set_connections_array);
	ClassDB::bind_method(D_METHOD("_get_connections_array"), &BlueprintGraph::_get_connections_array);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "base_type"), "set_base_type", "get_base_type");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "variables"), "set_variables", "get_variables");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "nodes", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "_set_nodes_array", "_get_nodes_array");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "connections", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "_set_connections_array", "_get_connections_array");
}
