/**************************************************************************/
/*  zhscript_editor_plugin.cpp                                            */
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

#include "zhscript_editor_plugin.h"

#include "../zhscript_transpiler.h"

#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/object/callable_mp.h"
#include "editor/editor_node.h"
#include "editor/file_system/editor_file_system.h"

#include <string>

static const char *ZS_EXTENSION = "zs";

bool ZhScriptEditorPlugin::_compile_file(const String &p_zs_path, bool p_force) {
	const String gd_path = p_zs_path.get_basename() + ".gd";

	if (!p_force && FileAccess::exists(gd_path) && FileAccess::get_modified_time(gd_path) >= FileAccess::get_modified_time(p_zs_path)) {
		return true; // Already up to date.
	}

	Error err = OK;
	const String source = FileAccess::get_file_as_string(p_zs_path, &err);
	if (err != OK) {
		ERR_PRINT(vformat(TTR("ZhScript: could not read %s."), p_zs_path));
		return false;
	}

	// Never overwrite a hand-written script that happens to share the name.
	if (FileAccess::exists(gd_path)) {
		const String existing = FileAccess::get_file_as_string(gd_path, &err);
		if (err == OK && !existing.contains(String::utf8(zhscript::GENERATED_MARKER))) {
			ERR_PRINT(vformat(TTR("ZhScript: %s exists and was not generated from a .zs file. Rename one of them."), gd_path));
			return false;
		}
	}

	const CharString utf8 = source.utf8();
	const zhscript::Result result = zhscript::transpile(std::string(utf8.get_data(), utf8.length()));
	for (const std::string &w : result.warnings) {
		WARN_PRINT(vformat("%s: %s", p_zs_path, String::utf8(w.c_str())));
	}

	Ref<FileAccess> out = FileAccess::open(gd_path, FileAccess::WRITE, &err);
	if (err != OK || out.is_null()) {
		ERR_PRINT(vformat(TTR("ZhScript: could not write %s."), gd_path));
		return false;
	}
	out->store_string(String::utf8(result.code.c_str()));
	out.unref();

	if (EditorFileSystem::get_singleton()) {
		EditorFileSystem::get_singleton()->update_file(gd_path);
	}
	return true;
}

void ZhScriptEditorPlugin::_resource_saved(const Ref<Resource> &p_resource) {
	if (p_resource.is_null()) {
		return;
	}
	const String path = p_resource->get_path();
	if (path.get_extension().to_lower() == ZS_EXTENSION) {
		_compile_file(path, true);
	}
}

void ZhScriptEditorPlugin::_collect(const String &p_dir, Vector<String> &r_files) const {
	Ref<DirAccess> da = DirAccess::open(p_dir);
	if (da.is_null()) {
		return;
	}
	da->list_dir_begin();
	String name = da->get_next();
	while (!name.is_empty()) {
		if (!name.begins_with(".")) {
			const String full = p_dir.path_join(name);
			if (da->current_is_dir()) {
				// A nested project (or the addons of one) is not ours to touch.
				if (!FileAccess::exists(full.path_join("project.godot"))) {
					_collect(full, r_files);
				}
			} else if (name.get_extension().to_lower() == ZS_EXTENSION) {
				r_files.push_back(full);
			}
		}
		name = da->get_next();
	}
	da->list_dir_end();
}

void ZhScriptEditorPlugin::_compile_all() {
	Vector<String> files;
	_collect("res://", files);
	int ok = 0;
	for (const String &f : files) {
		if (_compile_file(f, true)) {
			ok++;
		}
	}
	print_line(vformat(TTR("ZhScript: compiled %d of %d files."), ok, files.size()));
}

void ZhScriptEditorPlugin::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			EditorNode::get_singleton()->connect("resource_saved", callable_mp(this, &ZhScriptEditorPlugin::_resource_saved));
			add_tool_menu_item(TTR("Compile All ZhScript Files"), callable_mp(this, &ZhScriptEditorPlugin::_compile_all));
		} break;

		case NOTIFICATION_EXIT_TREE: {
			remove_tool_menu_item(TTR("Compile All ZhScript Files"));
			if (EditorNode::get_singleton()->is_connected("resource_saved", callable_mp(this, &ZhScriptEditorPlugin::_resource_saved))) {
				EditorNode::get_singleton()->disconnect("resource_saved", callable_mp(this, &ZhScriptEditorPlugin::_resource_saved));
			}
		} break;
	}
}
