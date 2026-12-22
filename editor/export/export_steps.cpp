/**************************************************************************/
/*  export_steps.cpp                                                      */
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

#include "export_steps.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "editor/editor_node.h"
#include "editor/export/editor_export.h"

namespace {
// Split at spaces. Double quotes keep an argument together.
Vector<String> split_arguments(const String &p_command) {
	Vector<String> arguments;
	String current;
	bool quoted = false;
	bool started = false;
	for (int i = 0; i < p_command.length(); i++) {
		const char32_t c = p_command[i];
		if (c == '"') {
			quoted = !quoted;
			started = true;
		} else if (!quoted && (c == ' ' || c == '\t')) {
			if (started) {
				arguments.push_back(current);
			}
			current = String();
			started = false;
		} else {
			current += c;
			started = true;
		}
	}
	if (started) {
		arguments.push_back(current);
	}
	return arguments;
}

String find_program(const String &p_variable, const String &p_name) {
	const String configured = OS::get_singleton()->get_environment(p_variable).strip_edges();
	if (!configured.is_empty()) {
		return configured;
	}
#ifndef WINDOWS_ENABLED
	// Applications started from the desktop do not get the search path of a terminal.
	const String home = OS::get_singleton()->get_environment("HOME");
	for (const String &folder : { home.path_join(".local/bin"), String("/opt/homebrew/bin"), String("/usr/local/bin") }) {
		if (FileAccess::exists(folder.path_join(p_name))) {
			return folder.path_join(p_name);
		}
	}
#endif
	return p_name;
}

// Choose the program that runs a script from its extension.
void add_interpreter(const String &p_script, List<String> &r_arguments) {
	const String extension = p_script.get_extension().to_lower();
	if (extension == "ps1") {
#ifdef WINDOWS_ENABLED
		r_arguments.push_back(find_program("POWERSHELL", "powershell.exe"));
#else
		r_arguments.push_back(find_program("POWERSHELL", "pwsh"));
#endif
		for (const char *argument : { "-NoProfile", "-ExecutionPolicy", "Bypass", "-File" }) {
			r_arguments.push_back(argument);
		}
	} else if (extension == "py") {
#ifdef WINDOWS_ENABLED
		r_arguments.push_back(find_program("PYTHON", "python.exe"));
#else
		r_arguments.push_back(find_program("PYTHON", "python3"));
#endif
	} else if (extension == "sh") {
		r_arguments.push_back("bash");
	} else if (extension == "bat" || extension == "cmd") {
		r_arguments.push_back("cmd.exe");
		r_arguments.push_back("/c");
	}
}

String decode(const Vector<uint8_t> &p_bytes) {
	String text;
	if (p_bytes.is_empty()) {
		return text;
	}
	if (text.append_utf8(reinterpret_cast<const char *>(p_bytes.ptr()), p_bytes.size()) != OK) {
		text = OS::get_singleton()->multibyte_to_string("", p_bytes);
	}
	return text;
}

void read_available(const Ref<FileAccess> &p_pipe, Vector<uint8_t> &r_bytes) {
	uint8_t buffer[4096];
	while (p_pipe.is_valid()) {
		const uint64_t count = p_pipe->get_buffer(buffer, sizeof(buffer));
		if (count == 0) {
			return;
		}
		const int64_t size = r_bytes.size();
		r_bytes.resize(size + count);
		memcpy(r_bytes.ptrw() + size, buffer, count);
	}
}

bool path_exists(const String &p_path) {
	return FileAccess::exists(p_path) || DirAccess::exists(p_path);
}

// A virus scanner or an indexer can briefly hold new files on Windows.
bool move(const String &p_from, const String &p_to) {
	DirAccess::make_dir_recursive_absolute(p_to.get_base_dir());
	for (int i = 0; i < 40; i++) {
		if (DirAccess::rename_absolute(p_from, p_to) == OK) {
			return true;
		}
		OS::get_singleton()->delay_usec(50000);
	}
	return false;
}

bool erase_folder(const String &p_folder) {
	for (int i = 0; i < 20 && DirAccess::exists(p_folder); i++) {
		Ref<DirAccess> dir = DirAccess::open(p_folder);
		if (dir.is_valid()) {
			dir->set_include_hidden(true);
			dir->erase_contents_recursive();
		}
		dir.unref(); // Windows cannot remove a directory that is still open.
		if (DirAccess::remove_absolute(p_folder) == OK) {
			return true;
		}
		OS::get_singleton()->delay_usec(50000);
	}
	return !DirAccess::exists(p_folder);
}

// Mac bundles are replaced as a whole. Their signature covers every file.
bool is_bundle(const String &p_path) {
	const String extension = p_path.get_extension().to_lower();
	return extension == "app" || extension == "framework" || extension == "xcframework" || extension == "bundle";
}

struct Publisher {
	String staging;
	String target;
	String backup;
	Vector<String> replaced; // Moved from the target to the backup.
	Vector<String> added; // Moved from the staging folder to the target.
	Dictionary files; // Size and time of what this export put there.

	bool replace(const String &p_path) {
		if (!path_exists(target.path_join(p_path))) {
			return true;
		}
		if (!move(target.path_join(p_path), backup.path_join(p_path))) {
			return false;
		}
		replaced.push_back(p_path);
		return true;
	}

	bool add(const String &p_folder) {
		Ref<DirAccess> dir = DirAccess::open(staging.path_join(p_folder));
		if (dir.is_null()) {
			return false;
		}
		dir->set_include_hidden(true);
		PackedStringArray names = dir->get_files();
		const int file_count = names.size();
		names.append_array(dir->get_directories());
		for (int i = 0; i < names.size(); i++) {
			const String path = p_folder.path_join(names[i]);
			const bool is_file = i < file_count;
			// Folders can hold files of the user or of the application, so merge them.
			if (!is_file && !dir->is_link(names[i]) && !is_bundle(path)) {
				if (FileAccess::exists(target.path_join(path)) && !replace(path)) {
					return false;
				}
				if (DirAccess::make_dir_recursive_absolute(target.path_join(path)) != OK || !add(path)) {
					return false;
				}
				continue;
			}
			if (!replace(path) || !move(staging.path_join(path), target.path_join(path))) {
				return false;
			}
			added.push_back(path);
			if (is_file) {
				files[path] = identify(path);
			}
		}
		return true;
	}

	String identify(const String &p_path) const {
		const String path = target.path_join(p_path);
		return vformat("%d %d", FileAccess::get_size(path), FileAccess::get_modified_time(path));
	}

	// Remove what the previous export put there and this one did not, unless it changed since.
	bool remove_old(const Dictionary &p_previous) {
		for (const KeyValue<Variant, Variant> &E : p_previous) {
			const String path = E.key;
			if (path.is_absolute_path() || path.simplify_path().begins_with("..") || files.has(path) ||
					!FileAccess::exists(target.path_join(path)) || identify(path) != String(E.value)) {
				continue;
			}
			if (!replace(path)) {
				return false;
			}
			// Only succeeds for folders that are empty now.
			for (String folder = path.get_base_dir(); !folder.is_empty(); folder = folder.get_base_dir()) {
				if (!DirAccess::get_files_at(target.path_join(folder)).is_empty() || !DirAccess::get_directories_at(target.path_join(folder)).is_empty() ||
						DirAccess::remove_absolute(target.path_join(folder)) != OK) {
					break;
				}
			}
		}
		return true;
	}

	bool restore() {
		bool restored = true;
		for (int i = added.size() - 1; i >= 0; i--) {
			restored = move(target.path_join(added[i]), staging.path_join(added[i])) && restored;
		}
		for (int i = replaced.size() - 1; i >= 0; i--) {
			restored = move(backup.path_join(replaced[i]), target.path_join(replaced[i])) && restored;
		}
		return restored;
	}
};
} // namespace

// One command for each line. Lines that start with # are comments.
Vector<String> ExportSteps::get_commands(const String &p_text) {
	Vector<String> commands;
	for (const String &line : p_text.split("\n")) {
		const String command = line.strip_edges();
		if (!command.is_empty() && !command.begins_with("#")) {
			commands.push_back(command);
		}
	}
	return commands;
}

// The plugins of add-ons that take part in an export, for the export window.
PackedStringArray ExportSteps::get_plugins(const Ref<EditorExportPreset> &p_preset) {
	PackedStringArray plugins;
	for (const Ref<EditorExportPlugin> &plugin : EditorExport::get_singleton()->get_export_plugins()) {
		// The plugins of the engine itself are part of the export.
		const ClassDB::APIType api = ClassDB::get_api_type(plugin->get_class_name());
		if ((plugin->get_script_instance() || api == ClassDB::API_EXTENSION || api == ClassDB::API_EDITOR_EXTENSION) && plugin->supports_platform(p_preset->get_platform())) {
			plugins.push_back(plugin->get_name());
		}
	}
	return plugins;
}

int ExportSteps::_count_errors() const {
	int count = 0;
	for (int i = 0; i < platform->get_message_count(); i++) {
		count += platform->get_message(i).msg_type >= EditorExportPlatform::EXPORT_MESSAGE_ERROR ? 1 : 0;
	}
	return count;
}

Error ExportSteps::_run_scripts(const String &p_commands, const String &p_when) {
	const Vector<String> commands = get_commands(p_commands);
	if (commands.is_empty() || skip_scripts) {
		return OK;
	}
	const String mode = debug ? "debug" : "release";
	const String os_name = platform->get_os_name();
	const HashMap<String, String> variables = {
		{ "GODOT_EXPORT_PATH", output },
		{ "GODOT_EXPORT_PLATFORM", os_name },
		{ "GODOT_EXPORT_PRESET", preset->get_name() },
		{ "GODOT_EXPORT_MODE", mode },
	};
	for (const KeyValue<String, String> &E : variables) {
		OS::get_singleton()->set_environment(E.key, E.value);
	}

	// Python otherwise writes to a pipe in the encoding of the system and fails on other characters.
	const bool set_encoding = !OS::get_singleton()->has_environment("PYTHONIOENCODING");
	if (set_encoding) {
		OS::get_singleton()->set_environment("PYTHONIOENCODING", "utf-8");
	}

	Error result = OK;
	EditorProgress progress("export_scripts", p_when, commands.size(), true);
	for (int i = 0; i < commands.size() && result == OK; i++) {
		Vector<String> parts = split_arguments(commands[i]);
		for (String &part : parts) {
			part = part.replace("{path}", output).replace("{platform}", os_name).replace("{preset}", preset->get_name()).replace("{mode}", mode).replace("{editor}", OS::get_singleton()->get_executable_path());
			if (part.begins_with("res://")) {
				part = ProjectSettings::get_singleton()->globalize_path(part);
			}
		}
		if (parts.is_empty()) {
			continue;
		}
		const String title = vformat("%d/%d %s", i + 1, commands.size(), commands[i]);
		print_line(p_when + ": " + title);
		if (progress.step(title, i, true)) {
			result = ERR_SKIP;
			break;
		}

		List<String> arguments;
		add_interpreter(parts[0], arguments);
		for (const String &part : parts) {
			arguments.push_back(part);
		}
		const String program = arguments.front()->get();
		arguments.pop_front();

		const uint64_t start = OS::get_singleton()->get_ticks_msec();
		const Dictionary process = OS::get_singleton()->execute_with_pipe(program, arguments, false);
		if (process.is_empty()) {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, p_when, vformat(TTR("Could not start: %s"), commands[i]));
			result = ERR_CANT_FORK;
			break;
		}
		const ProcessID pid = int64_t(process["pid"]);
		const Ref<FileAccess> stdout_pipe = process["stdio"];
		const Ref<FileAccess> stderr_pipe = process["stderr"];
		Vector<uint8_t> log;
		Vector<uint8_t> error_log;
		int64_t printed = 0;
		bool running = true;
		while (running) {
			running = OS::get_singleton()->is_process_running(pid);
			read_available(stdout_pipe, log); // Once more after it ended.
			read_available(stderr_pipe, error_log);
			int64_t line_end = log.size();
			while (running && line_end > printed && log[line_end - 1] != '\n') {
				line_end--;
			}
			String status = title;
			bool changed = false;
			if (line_end > printed) {
				const String text = decode(log.slice(printed, line_end)).strip_edges(false, true);
				printed = line_end;
				if (!text.is_empty()) {
					print_line(text);
					changed = true;
					status += "\n" + text.get_slice("\n", text.get_slice_count("\n") - 1).left(120);
				}
			}
			// The window needs regular updates to react to Cancel. A console would repeat the line.
			if ((changed || !EditorNode::get_singleton()->is_cmdline_mode()) && progress.step(status, i, false)) {
				OS::get_singleton()->kill(pid);
				result = ERR_SKIP;
				break;
			}
			if (running) {
				OS::get_singleton()->delay_usec(20000);
			}
		}
		if (result == ERR_SKIP) {
			break;
		}

		const int exit_code = OS::get_singleton()->get_process_exit_code(pid);
		const String errors = decode(error_log).strip_edges();
		if (!errors.is_empty()) {
			print_line(errors);
		}
		if (exit_code != 0) {
			// The end of the output usually holds the reason.
			const String text = (decode(log).strip_edges() + "\n" + errors).strip_edges();
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, p_when, vformat(TTR("%s failed with exit code %d."), commands[i], exit_code) + "\n" + text.right(4000));
			result = FAILED;
		} else {
			platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_INFO, p_when, vformat(TTR("%s finished in %.1f s."), commands[i], (OS::get_singleton()->get_ticks_msec() - start) / 1000.0));
		}
	}
	for (const KeyValue<String, String> &E : variables) {
		OS::get_singleton()->unset_environment(E.key);
	}
	if (set_encoding) {
		OS::get_singleton()->unset_environment("PYTHONIOENCODING");
	}
	return result;
}

Error ExportSteps::_publish() {
	const String folder = target.get_base_dir();
	const String record_path = ProjectSettings::get_singleton()->globalize_path(ProjectSettings::get_singleton()->get_project_data_path()).path_join("exported_files").path_join(target.md5_text() + ".json");

	Publisher publisher;
	publisher.staging = staging;
	publisher.target = folder;
	publisher.backup = staging + "-old";
	Dictionary previous;
	if (FileAccess::exists(record_path)) {
		previous = JSON::parse_string(FileAccess::get_file_as_string(record_path));
	}
	if (!publisher.add(String()) || !publisher.remove_old(previous)) {
		String message = vformat(TTR("Could not replace the previous export in \"%s\". A file may still be in use."), folder);
		if (publisher.restore()) {
			erase_folder(publisher.backup);
		} else {
			message += "\n" + vformat(TTR("Some of its files are in \"%s\"."), publisher.backup);
		}
		platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, TTR("Export"), message);
		return ERR_FILE_CANT_WRITE;
	}
	if (!erase_folder(publisher.backup)) {
		platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_WARNING, TTR("Export"), vformat(TTR("The previous export is still in use. Delete \"%s\" later."), publisher.backup));
	}
	DirAccess::make_dir_recursive_absolute(record_path.get_base_dir());
	Ref<FileAccess> record = FileAccess::open(record_path, FileAccess::WRITE);
	if (record.is_valid()) {
		record->store_string(JSON::stringify(publisher.files));
	}
	return OK;
}

Error ExportSteps::begin() {
	errors_before = _count_errors();
	return _run_scripts(preset->get_scripts_before(), TTR("Before Export"));
}

Error ExportSteps::finish(Error p_error) {
	if (p_error == OK && _count_errors() > errors_before) {
		p_error = FAILED;
	}
	if (p_error == OK) {
		p_error = _run_scripts(preset->get_scripts_after(), TTR("After Export"));
	}
	if (p_error == OK && !staging.is_empty()) {
		p_error = _publish();
	}
	return p_error;
}

Error ExportSteps::export_project(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path) {
	const Ref<EditorExportPlatform> platform = p_preset->get_platform();
	String path = p_path;
	if (!path.is_absolute_path()) {
		path = ProjectSettings::get_singleton()->globalize_path("res://").path_join(path);
	}
	path = path.simplify_path();
	if (!DirAccess::exists(path.get_base_dir())) {
		return platform->export_project(p_preset, p_debug, path, 0); // Reports the missing folder.
	}
	ExportSteps steps(p_preset, p_debug, path, true);
	Error err = steps.begin();
	if (err == OK) {
		err = steps.finish(platform->export_project(p_preset, p_debug, steps.get_output(), 0));
	}
	return err;
}

ExportSteps::ExportSteps(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path, bool p_staged) {
	platform = p_preset->get_platform();
	preset = p_preset;
	debug = p_debug;
	// For build tools that run the same scripts themselves.
	skip_scripts = OS::get_singleton()->get_environment("GODOT_SKIP_EXPORT_SCRIPTS") == "1";
	target = p_path;
	output = p_path;
	if (p_staged) {
		// In the same folder, so that moving the result is instant.
		const String base = p_path.get_base_dir().path_join(".export-" + itos(OS::get_singleton()->get_process_id()));
		staging = base;
		for (int i = 1; DirAccess::exists(staging) || DirAccess::exists(staging + "-old"); i++) {
			staging = base + "-" + itos(i);
		}
		DirAccess::make_dir_recursive_absolute(staging);
		output = staging.path_join(p_path.get_file());
	}
}

ExportSteps::~ExportSteps() {
	if (!staging.is_empty()) {
		erase_folder(staging);
	}
}
