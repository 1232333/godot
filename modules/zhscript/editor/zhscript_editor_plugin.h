/**************************************************************************/
/*  zhscript_editor_plugin.h                                              */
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

#include "editor/plugins/editor_plugin.h"

// Keeps `x.gd` in sync with `x.zs`: compiles a ZhScript file every time it is saved in the
// editor, and offers "Compile All" in the Project > Tools menu. The generated .gd is what the
// engine actually runs, so projects work unchanged on every platform (including Android) and in
// exported games, and GDScript error line numbers match the .zs source 1:1.
class ZhScriptEditorPlugin : public EditorPlugin {
	GDCLASS(ZhScriptEditorPlugin, EditorPlugin);

	void _resource_saved(const Ref<Resource> &p_resource);
	void _compile_all();
	void _collect(const String &p_dir, Vector<String> &r_files) const;
	// Returns true if the .gd file is now up to date.
	bool _compile_file(const String &p_zs_path, bool p_force);

protected:
	void _notification(int p_what);

public:
	virtual String get_plugin_name() const override { return "ZhScript"; }
};
