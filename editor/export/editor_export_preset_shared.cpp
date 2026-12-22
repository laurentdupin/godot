/**************************************************************************/
/*  editor_export_preset_shared.cpp                                       */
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

// Settings that the platforms of a profile share. The presets always hold complete values,
// so exporting does not depend on this file: shared values are copied into each
// preset that does not override them.

#include "editor_export_preset.h"

#include "editor/export/editor_export.h"

static const char *GROUP_NAMES[EditorExportPreset::SHARED_GROUP_MAX] = {
	"resources",
	"patching",
	"features",
	"encryption",
	"scripts",
	"steps",
};

static bool is_windows_version(const StringName &p_option) {
	return p_option == SNAME("application/file_version") || p_option == SNAME("application/product_version");
}

// Platforms name the same value differently.
StringName EditorExportPreset::get_shared_option(const StringName &p_option) {
	static const HashMap<StringName, StringName> options = {
		{ "application/product_name", "application/product_name" },
		{ "package/name", "application/product_name" },
		{ "application/company_name", "application/company_name" },
		{ "application/copyright", "application/copyright" },
		{ "application/file_version", "application/version" },
		{ "application/product_version", "application/version" },
		{ "application/short_version", "application/version" },
		{ "application/version", "application/version" },
		{ "version/name", "application/version" },
		{ "application/bundle_identifier", "application/identifier" },
		{ "package/unique_name", "application/identifier" },
		{ "application/icon", "application/icon" },
		{ "application/icon_interpolation", "application/icon_interpolation" },
		{ "binary_format/embed_pck", "binary_format/embed_pck" },
		{ "debug/export_console_wrapper", "debug/export_console_wrapper" },
		{ "shader_baker/enabled", "shader_baker/enabled" },
	};
	const StringName *shared = options.getptr(p_option);
	return shared ? *shared : StringName();
}

// Windows stores versions with exactly four numbers.
Variant EditorExportPreset::_shared_to_option(const StringName &p_option, const Variant &p_value) {
	if (!is_windows_version(p_option)) {
		return p_value;
	}
	const String version = p_value;
	const PackedStringArray parts = version.split(".");
	if (version.is_empty() || parts.size() > 4) {
		return p_value;
	}
	for (const String &part : parts) {
		if (!part.is_valid_int()) {
			return p_value;
		}
	}
	return version + String(".0").repeat(4 - parts.size());
}

Variant EditorExportPreset::_option_to_shared(const StringName &p_option, const Variant &p_value) {
	const String version = p_value;
	if (is_windows_version(p_option) && version.get_slice_count(".") == 4 && version.ends_with(".0")) {
		return version.trim_suffix(".0");
	}
	return p_value;
}

// An empty identifier means that none was chosen yet. Platforms have their own default.
static bool is_unset_identifier(const StringName &p_shared, const Variant &p_value) {
	return p_shared == SNAME("application/identifier") && (String(p_value).is_empty() || String(p_value).contains("$genname"));
}

Ref<EditorExportPreset> EditorExportPreset::create_shared() {
	Ref<EditorExportPreset> shared;
	shared.instantiate();
	const auto add = [&](const PropertyInfo &p_info, const Variant &p_default) {
		shared->properties[p_info.name] = p_info;
		shared->values[p_info.name] = p_default;
	};
	add(PropertyInfo(Variant::STRING, "application/product_name", PROPERTY_HINT_PLACEHOLDER_TEXT, "Game Name"), "");
	add(PropertyInfo(Variant::STRING, "application/company_name", PROPERTY_HINT_PLACEHOLDER_TEXT, "Company Name"), "");
	add(PropertyInfo(Variant::STRING, "application/version", PROPERTY_HINT_PLACEHOLDER_TEXT, "Leave empty to use project version"), "");
	add(PropertyInfo(Variant::STRING, "application/identifier", PROPERTY_HINT_PLACEHOLDER_TEXT, "com.example.game"), "");
	add(PropertyInfo(Variant::STRING, "application/copyright"), "");
	add(PropertyInfo(Variant::STRING, "application/icon", PROPERTY_HINT_FILE, "*.png,*.webp,*.svg"), "");
	add(PropertyInfo(Variant::INT, "application/icon_interpolation", PROPERTY_HINT_ENUM, "Nearest neighbor,Bilinear,Cubic,Trilinear,Lanczos"), 4);
	add(PropertyInfo(Variant::BOOL, "binary_format/embed_pck"), false);
	add(PropertyInfo(Variant::INT, "debug/export_console_wrapper", PROPERTY_HINT_ENUM, "No,Debug Only,Debug and Release"), 1);
	add(PropertyInfo(Variant::BOOL, "shader_baker/enabled"), false);
	return shared;
}

bool EditorExportPreset::_group_matches(SharedGroup p_group, const Ref<EditorExportPreset> &p_other) const {
	switch (p_group) {
		case SHARED_GROUP_RESOURCES: {
			if (selected_files.size() != p_other->selected_files.size()) {
				return false;
			}
			for (const String &file : selected_files) {
				if (!p_other->selected_files.has(file)) {
					return false;
				}
			}
			return export_filter == p_other->export_filter && include_filter == p_other->include_filter && exclude_filter == p_other->exclude_filter &&
					unchanged_filter == p_other->unchanged_filter && dedicated_server == p_other->dedicated_server && get_customized_files() == p_other->get_customized_files();
		}
		case SHARED_GROUP_PATCHING:
			return patches == p_other->patches && patch_delta_encoding_enabled == p_other->patch_delta_encoding_enabled &&
					patch_delta_zstd_level == p_other->patch_delta_zstd_level && patch_delta_min_reduction == p_other->patch_delta_min_reduction &&
					patch_delta_include_filter == p_other->patch_delta_include_filter && patch_delta_exclude_filter == p_other->patch_delta_exclude_filter;
		case SHARED_GROUP_FEATURES:
			return custom_features == p_other->custom_features;
		case SHARED_GROUP_ENCRYPTION:
			return enc_in_filters_str == p_other->enc_in_filters_str && enc_ex_filters_str == p_other->enc_ex_filters_str && enc_pck == p_other->enc_pck &&
					enc_directory == p_other->enc_directory && seed == p_other->seed && script_key == p_other->script_key;
		case SHARED_GROUP_SCRIPTS:
			return script_mode == p_other->script_mode;
		case SHARED_GROUP_STEPS:
			return scripts_before == p_other->scripts_before && scripts_after == p_other->scripts_after;
		case SHARED_GROUP_MAX:
			break;
	}
	return true;
}

void EditorExportPreset::_copy_group(SharedGroup p_group, const Ref<EditorExportPreset> &p_other) {
	switch (p_group) {
		case SHARED_GROUP_RESOURCES: {
			export_filter = p_other->export_filter;
			include_filter = p_other->include_filter;
			exclude_filter = p_other->exclude_filter;
			unchanged_filter = p_other->unchanged_filter;
			dedicated_server = p_other->dedicated_server;
			selected_files = p_other->selected_files;
			customized_files = p_other->customized_files;
		} break;
		case SHARED_GROUP_PATCHING: {
			patches = p_other->patches;
			patch_delta_encoding_enabled = p_other->patch_delta_encoding_enabled;
			patch_delta_zstd_level = p_other->patch_delta_zstd_level;
			patch_delta_min_reduction = p_other->patch_delta_min_reduction;
			patch_delta_include_filter = p_other->patch_delta_include_filter;
			patch_delta_exclude_filter = p_other->patch_delta_exclude_filter;
		} break;
		case SHARED_GROUP_FEATURES: {
			custom_features = p_other->custom_features;
		} break;
		case SHARED_GROUP_ENCRYPTION: {
			enc_in_filters_str = p_other->enc_in_filters_str;
			enc_in_filters = p_other->enc_in_filters;
			enc_ex_filters_str = p_other->enc_ex_filters_str;
			enc_ex_filters = p_other->enc_ex_filters;
			enc_pck = p_other->enc_pck;
			enc_directory = p_other->enc_directory;
			seed = p_other->seed;
			script_key = p_other->script_key;
			is_script_key_resolved = false;
		} break;
		case SHARED_GROUP_SCRIPTS: {
			script_mode = p_other->script_mode;
		} break;
		case SHARED_GROUP_STEPS: {
			scripts_before = p_other->scripts_before;
			scripts_after = p_other->scripts_after;
		} break;
		case SHARED_GROUP_MAX:
			break;
	}
}

// Copies everything but the name, the export path and the profile.
void EditorExportPreset::copy_settings(const Ref<EditorExportPreset> &p_other) {
	for (int i = 0; i < SHARED_GROUP_MAX; i++) {
		_copy_group(SharedGroup(i), p_other);
		overridden_groups[i] = p_other->overridden_groups[i];
	}
	values = p_other->values;
	overridden_options = p_other->overridden_options;
}

void EditorExportPreset::_inherit_option(const StringName &p_option) {
	const StringName shared_option = get_shared_option(p_option);
	const Variant value = shared->values[shared_option];
	if (!is_unset_identifier(shared_option, value)) {
		values[p_option] = _shared_to_option(p_option, value);
	}
}

void EditorExportPreset::inherit_shared_settings() {
	for (int i = 0; i < SHARED_GROUP_MAX; i++) {
		const SharedGroup group = SharedGroup(i);
		if (!is_group_overridden(group) && !_group_matches(group, shared)) {
			_copy_group(group, shared);
		}
	}
	for (const KeyValue<StringName, PropertyInfo> &E : properties) {
		if (is_option_shared(E.key) && !is_option_overridden(E.key)) {
			_inherit_option(E.key);
		}
	}
}

// Settings that were changed outside of the editor, or saved by an editor
// without shared settings, must keep their effect. Treat them as overrides.
void EditorExportPreset::override_differences(const Vector<StringName> *p_options) {
	for (int i = 0; i < SHARED_GROUP_MAX; i++) {
		if (!_group_matches(SharedGroup(i), shared)) {
			overridden_groups[i] = true;
		}
	}
	for (const KeyValue<StringName, Variant> &E : values) {
		const StringName shared_option = get_shared_option(E.key);
		if (shared_option.is_empty() || (p_options && !p_options->has(E.key))) {
			continue;
		}
		const Variant &value = shared->values[shared_option];
		if (is_unset_identifier(shared_option, value) && is_unset_identifier(shared_option, E.value)) {
			continue;
		}
		if (_shared_to_option(E.key, value) != E.value) {
			overridden_options.insert(E.key);
		}
	}
}

// Find the settings that most presets agree on.
void EditorExportPreset::derive_from(const Vector<Ref<EditorExportPreset>> &p_presets) {
	for (int i = 0; i < SHARED_GROUP_MAX; i++) {
		int best = 0;
		Ref<EditorExportPreset> source;
		for (const Ref<EditorExportPreset> &candidate : p_presets) {
			int matches = 0;
			for (const Ref<EditorExportPreset> &preset : p_presets) {
				matches += preset->_group_matches(SharedGroup(i), candidate) ? 1 : 0;
			}
			if (matches > best) {
				best = matches;
				source = candidate;
			}
		}
		if (source.is_valid()) {
			_copy_group(SharedGroup(i), source);
		}
	}

	// Names usually are the name of the settings followed by the platform.
	int best_name = 0;
	for (const Ref<EditorExportPreset> &candidate : p_presets) {
		const String suffix = " " + candidate->platform->get_os_name();
		if (!candidate->name.ends_with(suffix)) {
			continue;
		}
		const String shared_name = candidate->name.trim_suffix(suffix);
		int matches = 0;
		for (const Ref<EditorExportPreset> &preset : p_presets) {
			matches += preset->name == shared_name + " " + preset->platform->get_os_name() ? 1 : 0;
		}
		if (matches > best_name) {
			best_name = matches;
			name = shared_name;
		}
	}

	HashMap<StringName, int> best;
	for (const Ref<EditorExportPreset> &candidate : p_presets) {
		for (const KeyValue<StringName, Variant> &E : candidate->values) {
			const StringName shared_option = get_shared_option(E.key);
			if (shared_option.is_empty() || is_unset_identifier(shared_option, E.value)) {
				continue;
			}
			// An empty text usually was not filled in yet, so any other value is better.
			if (E.value.get_type() == Variant::STRING && String(E.value).is_empty()) {
				continue;
			}
			const Variant value = _option_to_shared(E.key, E.value);
			int matches = 0;
			for (const Ref<EditorExportPreset> &preset : p_presets) {
				for (const KeyValue<StringName, Variant> &F : preset->values) {
					matches += get_shared_option(F.key) == shared_option && _shared_to_option(F.key, value) == F.value ? 1 : 0;
				}
			}
			if (!best.has(shared_option) || matches > best[shared_option]) {
				best[shared_option] = matches;
				values[shared_option] = value;
			}
		}
	}
}

bool EditorExportPreset::is_option_shared(const StringName &p_option) const {
	return shared.is_valid() && !get_shared_option(p_option).is_empty();
}

bool EditorExportPreset::is_option_overridden(const StringName &p_option) const {
	return overridden_options.has(p_option);
}

void EditorExportPreset::set_option_overridden(const StringName &p_option, bool p_overridden) {
	ERR_FAIL_COND(!is_option_shared(p_option));
	if (p_overridden) {
		overridden_options.insert(p_option);
	} else {
		overridden_options.erase(p_option);
	}
	EditorExport::singleton->save_presets();
	update_value_overrides();
}

bool EditorExportPreset::is_shared_option_different(const StringName &p_shared_option) const {
	const Variant value = shared->get(p_shared_option);
	for (const StringName &option : overridden_options) {
		const Variant *own_value = values.getptr(option);
		if (own_value && get_shared_option(option) == p_shared_option && *own_value != _shared_to_option(option, value)) {
			return true;
		}
	}
	return false;
}

bool EditorExportPreset::is_group_different(SharedGroup p_group) const {
	return !_group_matches(p_group, shared);
}

bool EditorExportPreset::is_group_overridden(SharedGroup p_group) const {
	ERR_FAIL_INDEX_V(p_group, SHARED_GROUP_MAX, false);
	return overridden_groups[p_group];
}

void EditorExportPreset::set_group_overridden(SharedGroup p_group, bool p_overridden) {
	ERR_FAIL_INDEX(p_group, SHARED_GROUP_MAX);
	overridden_groups[p_group] = p_overridden;
	EditorExport::singleton->save_presets();
}

PackedStringArray EditorExportPreset::get_shared_overrides() const {
	PackedStringArray overrides;
	for (int i = 0; i < SHARED_GROUP_MAX; i++) {
		if (overridden_groups[i]) {
			overrides.push_back(GROUP_NAMES[i]);
		}
	}
	for (const StringName &option : overridden_options) {
		overrides.push_back(option);
	}
	overrides.sort();
	return overrides;
}

void EditorExportPreset::set_shared_overrides(const PackedStringArray &p_overrides) {
	overridden_options.clear();
	for (int i = 0; i < SHARED_GROUP_MAX; i++) {
		overridden_groups[i] = p_overrides.has(GROUP_NAMES[i]);
	}
	for (const String &option : p_overrides) {
		if (!get_shared_option(option).is_empty()) {
			overridden_options.insert(option);
		}
	}
}
