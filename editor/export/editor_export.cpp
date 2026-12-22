/**************************************************************************/
/*  editor_export.cpp                                                     */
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

#include "editor_export.h"

#include "core/io/config_file.h"
#include "core/object/callable_mp.h"
#include "editor/settings/editor_settings.h"
#include "scene/main/timer.h"

EditorExport *EditorExport::singleton = nullptr;

void EditorExport::_save_settings(const Ref<ConfigFile> &p_config, const Ref<ConfigFile> &p_credentials, const String &p_section, const Ref<EditorExportPreset> &p_preset) {
	p_config->set_value(p_section, "dedicated_server", p_preset->is_dedicated_server());
	p_config->set_value(p_section, "custom_features", p_preset->get_custom_features());

	bool save_files = false;
	switch (p_preset->get_export_filter()) {
		case EditorExportPreset::EXPORT_ALL_RESOURCES: {
			p_config->set_value(p_section, "export_filter", "all_resources");
		} break;
		case EditorExportPreset::EXPORT_SELECTED_SCENES: {
			p_config->set_value(p_section, "export_filter", "scenes");
			save_files = true;
		} break;
		case EditorExportPreset::EXPORT_SELECTED_RESOURCES: {
			p_config->set_value(p_section, "export_filter", "resources");
			save_files = true;
		} break;
		case EditorExportPreset::EXCLUDE_SELECTED_RESOURCES: {
			p_config->set_value(p_section, "export_filter", "exclude");
			save_files = true;
		} break;
		case EditorExportPreset::EXPORT_CUSTOMIZED: {
			p_config->set_value(p_section, "export_filter", "customized");
			p_config->set_value(p_section, "customized_files", p_preset->get_customized_files());
			save_files = false;
		};
	}

	if (save_files) {
		Vector<String> export_files = p_preset->get_files_to_export();
		p_config->set_value(p_section, "export_files", export_files);
	}
	p_config->set_value(p_section, "include_filter", p_preset->get_include_filter());
	p_config->set_value(p_section, "exclude_filter", p_preset->get_exclude_filter());
	p_config->set_value(p_section, "unchanged_filter", p_preset->get_unchanged_filter());
	p_config->set_value(p_section, "scripts_before", p_preset->get_scripts_before());
	p_config->set_value(p_section, "scripts_after", p_preset->get_scripts_after());
	if (!p_preset->is_shared()) {
		p_config->set_value(p_section, "export_path", p_preset->get_export_path());
		p_config->set_value(p_section, "shared_overrides", p_preset->get_shared_overrides());
	}

	p_config->set_value(p_section, "patches", p_preset->get_patches());
	p_config->set_value(p_section, "patch_delta_encoding", p_preset->is_patch_delta_encoding_enabled());
	p_config->set_value(p_section, "patch_delta_compression_level_zstd", p_preset->get_patch_delta_zstd_level());
	p_config->set_value(p_section, "patch_delta_min_reduction", p_preset->get_patch_delta_min_reduction());
	p_config->set_value(p_section, "patch_delta_include_filters", p_preset->get_patch_delta_include_filter());
	p_config->set_value(p_section, "patch_delta_exclude_filters", p_preset->get_patch_delta_exclude_filter());

	p_config->set_value(p_section, "encryption_include_filters", p_preset->get_enc_in_filters_str());
	p_config->set_value(p_section, "encryption_exclude_filters", p_preset->get_enc_ex_filters_str());
	p_config->set_value(p_section, "seed", p_preset->get_seed());

	p_config->set_value(p_section, "encrypt_pck", p_preset->get_enc_pck());
	p_config->set_value(p_section, "encrypt_directory", p_preset->get_enc_directory());
	p_config->set_value(p_section, "script_export_mode", p_preset->get_script_export_mode());
	p_credentials->set_value(p_section, "script_encryption_key", p_preset->get_script_encryption_key());

	const String option_section = p_section + ".options";

	for (const KeyValue<StringName, Variant> &E : p_preset->values) {
		PropertyInfo *prop = p_preset->properties.getptr(E.key);
		if (prop && prop->usage & PROPERTY_USAGE_SECRET && prop->usage & PROPERTY_USAGE_STORAGE) {
			p_credentials->set_value(option_section, E.key, E.value);
		} else if (prop && prop->usage & PROPERTY_USAGE_STORAGE) {
			p_config->set_value(option_section, E.key, E.value);
		}
	}
}

void EditorExport::_save() {
	Ref<ConfigFile> config;
	Ref<ConfigFile> credentials;
	config.instantiate();
	credentials.instantiate();

	for (const KeyValue<Ref<EditorExportPlatform>, Ref<EditorExportPreset>> &E : runnable_presets) {
		config->set_value(RUNNABLE_SECTION_NAME, E.key->get_name(), E.value->get_name());
	}

	for (int i = 0; i < profiles.size(); i++) {
		const String section = PROFILE_SECTION_NAME + itos(i);
		config->set_value(section, "name", profiles[i]->get_name());
		_save_settings(config, credentials, section, profiles[i]);
	}

	for (int i = 0; i < export_presets.size(); i++) {
		Ref<EditorExportPreset> preset = export_presets[i];
		String section = "preset." + itos(i);

		config->set_value(section, "name", preset->get_name());
		config->set_value(section, "platform", preset->get_platform()->get_name());
		config->set_value(section, "profile", profiles.find(preset->get_shared()));
		_save_settings(config, credentials, section, preset);
	}

	config->save("res://export_presets.cfg");
	credentials->save("res://.godot/export_credentials.cfg");
}

void EditorExport::_inherit_shared_settings() {
	for (Ref<EditorExportPreset> &preset : export_presets) {
		if (preset->get_shared().is_valid()) {
			preset->inherit_shared_settings();
		}
	}
}

static String get_default_preset_name(const String &p_shared_name, const Ref<EditorExportPlatform> &p_platform) {
	return p_shared_name.is_empty() ? p_platform->get_name() : p_shared_name + " " + p_platform->get_os_name();
}

String EditorExport::generate_preset_name(const Ref<EditorExportPreset> &p_preset) const {
	const String base = get_default_preset_name(p_preset->get_shared()->get_name(), p_preset->get_platform());
	String preset_name = base;
	for (int attempt = 2; has_preset_with_name(preset_name, export_presets.find(p_preset)); attempt++) {
		preset_name = base + " " + itos(attempt);
	}
	return preset_name;
}

void EditorExport::set_profile_name(const Ref<EditorExportPreset> &p_profile, const String &p_name) {
	Vector<Ref<EditorExportPreset>> generated;
	for (const Ref<EditorExportPreset> &preset : export_presets) {
		if (preset->get_shared() != p_profile) {
			continue;
		}
		// Keep names that were chosen before profiles existed, since scripts can refer to them.
		const String base = get_default_preset_name(p_profile->get_name(), preset->get_platform());
		const String suffix = preset->get_name().trim_prefix(base);
		if (preset->get_name() == base || (suffix.begins_with(" ") && suffix.substr(1).is_valid_int())) {
			generated.push_back(preset);
		}
	}
	p_profile->set_name(p_name);
	for (const Ref<EditorExportPreset> &preset : generated) {
		preset->set_name(generate_preset_name(preset));
	}
}

Ref<EditorExportPreset> EditorExport::add_profile(const String &p_name) {
	String profile_name = p_name;
	for (int attempt = 2;; attempt++) {
		bool exists = false;
		for (const Ref<EditorExportPreset> &profile : profiles) {
			exists = exists || profile->get_name() == profile_name;
		}
		if (!exists) {
			break;
		}
		profile_name = (p_name + " " + itos(attempt)).strip_edges();
	}
	Ref<EditorExportPreset> profile = EditorExportPreset::create_shared();
	profile->set_name(profile_name);
	profiles.push_back(profile);
	save_presets();
	return profile;
}

Ref<EditorExportPreset> EditorExport::duplicate_preset(const Ref<EditorExportPreset> &p_preset, const Ref<EditorExportPreset> &p_profile) {
	Ref<EditorExportPreset> preset = p_preset->get_platform()->create_preset();
	preset->set_shared(p_profile);
	preset->set_name(generate_preset_name(preset));
	preset->copy_settings(p_preset);
	if (get_runnable_preset_for_platform(preset->get_platform()).is_null()) {
		set_runnable_preset(preset);
	}
	add_export_preset(preset);
	return preset;
}

Ref<EditorExportPreset> EditorExport::duplicate_profile(const Ref<EditorExportPreset> &p_profile) {
	Ref<EditorExportPreset> profile = add_profile(p_profile->get_name());
	profile->copy_settings(p_profile);
	const Vector<Ref<EditorExportPreset>> presets = export_presets;
	for (const Ref<EditorExportPreset> &preset : presets) {
		if (preset->get_shared() == p_profile) {
			duplicate_preset(preset, profile);
		}
	}
	return profile;
}

void EditorExport::remove_profile(const Ref<EditorExportPreset> &p_profile) {
	for (int i = export_presets.size() - 1; i >= 0; i--) {
		if (export_presets[i]->get_shared() == p_profile) {
			unset_runnable_preset(export_presets[i]);
			remove_export_preset(i);
		}
	}
	profiles.erase(p_profile);
	save_presets();
}

String EditorExport::get_platform_label(const Ref<EditorExportPreset> &p_preset) const {
	for (const Ref<EditorExportPreset> &preset : export_presets) {
		if (preset != p_preset && preset->get_shared() == p_preset->get_shared() && preset->get_platform() == p_preset->get_platform()) {
			return p_preset->get_name(); // The platform alone would be ambiguous.
		}
	}
	return p_preset->get_platform()->get_os_name();
}

void EditorExport::save_presets() {
	if (block_save) {
		return;
	}
	_inherit_shared_settings();
	save_timer->start();
}

void EditorExport::emit_presets_runnable_changed() {
	emit_signal(_export_presets_runnable_updated);
}

void EditorExport::_bind_methods() {
	ADD_SIGNAL(MethodInfo(_export_presets_updated));
	ADD_SIGNAL(MethodInfo(_export_presets_runnable_updated));
}

void EditorExport::add_export_platform(const Ref<EditorExportPlatform> &p_platform) {
	p_platform->initialize();
	export_platforms.push_back(p_platform);

	should_update_presets = true;
	should_reload_presets = true;
}

void EditorExport::remove_export_platform(const Ref<EditorExportPlatform> &p_platform) {
	export_platforms.erase(p_platform);
	p_platform->cleanup();

	should_update_presets = true;
	should_reload_presets = true;
}

int EditorExport::get_export_platform_count() const {
	return export_platforms.size();
}

int EditorExport::get_export_platform_index_by_name(const String &p_name) {
	for (int j = 0; j < get_export_platform_count(); j++) {
		Ref<EditorExportPlatform> plat = get_export_platform(j);
		if (!plat.is_null() && plat->get_name().nocasecmp_to(p_name) == 0) {
			return j;
		}
	}
	return -1;
}

bool EditorExport::has_preset_with_name(const String &p_name, int p_exclude_index) const {
	for (int i = 0; i < export_presets.size(); i++) {
		if (i == p_exclude_index) {
			continue;
		}
		if (export_presets[i]->get_name() == p_name) {
			return true;
		}
	}

	return false;
}

Ref<EditorExportPlatform> EditorExport::get_export_platform(int p_idx) {
	ERR_FAIL_INDEX_V(p_idx, export_platforms.size(), Ref<EditorExportPlatform>());

	return export_platforms[p_idx];
}

void EditorExport::add_export_preset(const Ref<EditorExportPreset> &p_preset, int p_at_pos) {
	if (!block_save && p_preset->get_shared().is_valid()) {
		p_preset->inherit_shared_settings();
	}
	if (p_at_pos < 0) {
		export_presets.push_back(p_preset);
	} else {
		export_presets.insert(p_at_pos, p_preset);
	}
	emit_presets_runnable_changed();
}

int EditorExport::get_export_preset_count() const {
	return export_presets.size();
}

Ref<EditorExportPreset> EditorExport::get_export_preset(int p_idx) {
	ERR_FAIL_INDEX_V(p_idx, export_presets.size(), Ref<EditorExportPreset>());
	return export_presets[p_idx];
}

void EditorExport::remove_export_preset(int p_idx) {
	export_presets.remove_at(p_idx);
	save_presets();
	emit_presets_runnable_changed();
}

void EditorExport::add_export_plugin(const Ref<EditorExportPlugin> &p_plugin) {
	if (!export_plugins.has(p_plugin)) {
		export_plugins.push_back(p_plugin);
		should_update_presets = true;
	}
}

void EditorExport::remove_export_plugin(const Ref<EditorExportPlugin> &p_plugin) {
	export_plugins.erase(p_plugin);
	should_update_presets = true;
}

Vector<Ref<EditorExportPlugin>> EditorExport::get_export_plugins() {
	return export_plugins;
}

void EditorExport::set_runnable_preset(const Ref<EditorExportPreset> &p_preset) {
	runnable_presets[p_preset->get_platform()] = p_preset;
	emit_presets_runnable_changed();
	save_presets();
}

void EditorExport::unset_runnable_preset(const Ref<EditorExportPreset> &p_preset) {
	const Ref<EditorExportPreset> *current = runnable_presets.getptr(p_preset->get_platform());
	if (current && *current == p_preset) {
		runnable_presets.erase(p_preset->get_platform());
		emit_presets_runnable_changed();
		save_presets();
	}
}

Ref<EditorExportPreset> EditorExport::get_runnable_preset_for_platform(const Ref<EditorExportPlatform> &p_for_platform) const {
	const Ref<EditorExportPreset> *preset = runnable_presets.getptr(p_for_platform);
	return preset ? *preset : Ref<EditorExportPreset>();
}

void EditorExport::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			load_config();
		} break;

		case NOTIFICATION_PROCESS: {
			update_export_presets();
		} break;

		case NOTIFICATION_EXIT_TREE: {
			for (int i = 0; i < export_platforms.size(); i++) {
				export_platforms.write[i]->cleanup();
			}
		} break;

		case EditorSettings::NOTIFICATION_EDITOR_SETTINGS_CHANGED: {
			for (int i = 0; i < export_platforms.size(); i++) {
				export_platforms.write[i]->notification(p_what);
			}
		} break;
	}
}

void EditorExport::_load_settings(const Ref<ConfigFile> &p_config, const Ref<ConfigFile> &p_credentials, const String &p_section, const Ref<EditorExportPreset> &p_preset, Vector<StringName> *r_options) {
	p_preset->set_dedicated_server(p_config->get_value(p_section, "dedicated_server", false));

	if (p_config->has_section_key(p_section, "custom_features")) {
		p_preset->set_custom_features(p_config->get_value(p_section, "custom_features"));
	}

	String export_filter = p_config->get_value(p_section, "export_filter");

	bool get_files = false;

	if (export_filter == "all_resources") {
		p_preset->set_export_filter(EditorExportPreset::EXPORT_ALL_RESOURCES);
	} else if (export_filter == "scenes") {
		p_preset->set_export_filter(EditorExportPreset::EXPORT_SELECTED_SCENES);
		get_files = true;
	} else if (export_filter == "resources") {
		p_preset->set_export_filter(EditorExportPreset::EXPORT_SELECTED_RESOURCES);
		get_files = true;
	} else if (export_filter == "exclude") {
		p_preset->set_export_filter(EditorExportPreset::EXCLUDE_SELECTED_RESOURCES);
		get_files = true;
	} else if (export_filter == "customized") {
		p_preset->set_export_filter(EditorExportPreset::EXPORT_CUSTOMIZED);
		p_preset->set_customized_files(p_config->get_value(p_section, "customized_files", Dictionary()));
		get_files = false;
	}

	if (get_files) {
		Vector<String> files = p_config->get_value(p_section, "export_files");

		for (int i = 0; i < files.size(); i++) {
			if (!FileAccess::exists(files[i])) {
				p_preset->remove_export_file(files[i]);
			} else {
				p_preset->add_export_file(files[i]);
			}
		}
	}

	p_preset->set_include_filter(p_config->get_value(p_section, "include_filter"));
	p_preset->set_exclude_filter(p_config->get_value(p_section, "exclude_filter"));
	p_preset->set_unchanged_filter(p_config->get_value(p_section, "unchanged_filter", ""));
	p_preset->set_scripts_before(p_config->get_value(p_section, "scripts_before", ""));
	p_preset->set_scripts_after(p_config->get_value(p_section, "scripts_after", ""));
	p_preset->set_export_path(p_config->get_value(p_section, "export_path", ""));
	p_preset->set_shared_overrides(p_config->get_value(p_section, "shared_overrides", PackedStringArray()));
	p_preset->set_script_export_mode(p_config->get_value(p_section, "script_export_mode", EditorExportPreset::MODE_SCRIPT_BINARY_TOKENS_COMPRESSED));
	p_preset->set_patches(p_config->get_value(p_section, "patches", Vector<String>()));

	if (p_config->has_section_key(p_section, "patch_delta_encoding")) {
		p_preset->set_patch_delta_encoding_enabled(p_config->get_value(p_section, "patch_delta_encoding"));
	}
	if (p_config->has_section_key(p_section, "patch_delta_compression_level_zstd")) {
		p_preset->set_patch_delta_zstd_level(p_config->get_value(p_section, "patch_delta_compression_level_zstd"));
	}
	if (p_config->has_section_key(p_section, "patch_delta_min_reduction")) {
		p_preset->set_patch_delta_min_reduction(p_config->get_value(p_section, "patch_delta_min_reduction"));
	}
	if (p_config->has_section_key(p_section, "patch_delta_include_filters")) {
		p_preset->set_patch_delta_include_filter(p_config->get_value(p_section, "patch_delta_include_filters"));
	}
	if (p_config->has_section_key(p_section, "patch_delta_exclude_filters")) {
		p_preset->set_patch_delta_exclude_filter(p_config->get_value(p_section, "patch_delta_exclude_filters"));
	}

	if (p_config->has_section_key(p_section, "seed")) {
		p_preset->set_seed(p_config->get_value(p_section, "seed"));
	}
	if (p_config->has_section_key(p_section, "encrypt_pck")) {
		p_preset->set_enc_pck(p_config->get_value(p_section, "encrypt_pck"));
	}
	if (p_config->has_section_key(p_section, "encrypt_directory")) {
		p_preset->set_enc_directory(p_config->get_value(p_section, "encrypt_directory"));
	}
	if (p_config->has_section_key(p_section, "encryption_include_filters")) {
		p_preset->set_enc_in_filters_str(p_config->get_value(p_section, "encryption_include_filters"));
	}
	if (p_config->has_section_key(p_section, "encryption_exclude_filters")) {
		p_preset->set_enc_ex_filters_str(p_config->get_value(p_section, "encryption_exclude_filters"));
	}
	if (p_credentials->has_section_key(p_section, "script_encryption_key")) {
		p_preset->set_script_encryption_key(p_credentials->get_value(p_section, "script_encryption_key"));
	}

	const String option_section = p_section + ".options";

	Vector<String> options = p_config->get_section_keys(option_section);

	for (const String &E : options) {
		Variant value = p_config->get_value(option_section, E);
		p_preset->set(E, value);
		if (r_options) {
			r_options->push_back(E);
		}
	}

	if (p_credentials->has_section(option_section)) {
		options = p_credentials->get_section_keys(option_section);

		for (const String &E : options) {
			// Drop values for secret properties that no longer exist, or during the next save they would end up in the regular config file.
			if (p_preset->get_properties().has(E)) {
				Variant value = p_credentials->get_value(option_section, E);
				p_preset->set(E, value);
			}
		}
	}
}

void EditorExport::load_config() {
	Ref<ConfigFile> config;
	config.instantiate();
	Error err = config->load("res://export_presets.cfg");
	if (err != OK) {
		return;
	}

	Ref<ConfigFile> credentials;
	credentials.instantiate();
	err = credentials->load("res://.godot/export_credentials.cfg");
	if (!(err == OK || err == ERR_FILE_NOT_FOUND)) {
		return;
	}

	HashMap<String, String> runnable_loading;
	if (config->has_section(RUNNABLE_SECTION_NAME)) {
		for (const String &platform_name : config->get_section_keys(RUNNABLE_SECTION_NAME)) {
			runnable_loading[platform_name] = config->get_value(RUNNABLE_SECTION_NAME, platform_name);
		}
	}

	block_save = true;

	profiles.clear();
	while (config->has_section(PROFILE_SECTION_NAME + itos(profiles.size()))) {
		const String section = PROFILE_SECTION_NAME + itos(profiles.size());
		Ref<EditorExportPreset> profile = EditorExportPreset::create_shared();
		profile->set_name(config->get_value(section, "name", ""));
		_load_settings(config, credentials, section, profile, nullptr);
		profiles.push_back(profile);
	}
	const bool has_profiles = !profiles.is_empty();

	Vector<Vector<StringName>> loaded_options;
	Vector<int> loaded_profiles;
	int index = 0;
	while (true) {
		String section = "preset." + itos(index);
		if (!config->has_section(section)) {
			break;
		}

		String platform = config->get_value(section, "platform");
#ifndef DISABLE_DEPRECATED
		// Compatibility with Linux platform before 4.3.
		if (platform == "Linux/X11") {
			platform = "Linux";
		}
#endif

		Ref<EditorExportPreset> preset;

		for (Ref<EditorExportPlatform> &export_platform : export_platforms) {
			if (export_platform->get_name() == platform) {
				preset = export_platform->create_preset();

				const String preset_name = config->get_value(section, "name");
				preset->set_name(preset_name);

				const String *runnable_preset = runnable_loading.getptr(export_platform->get_name());
				if (runnable_preset && *runnable_preset == preset_name) {
					runnable_presets[export_platform] = preset;
				}
				break;
			}
		}

		if (preset.is_null()) {
			index++;
			continue; // Unknown platform, skip without error (platform might be loaded later).
		}

#ifndef DISABLE_DEPRECATED
		bool legacy_runnable = config->get_value(section, "runnable", false);
		if (legacy_runnable) {
			preset->set_runnable(true);
		}
#endif
		Vector<StringName> options;
		_load_settings(config, credentials, section, preset, &options);
		loaded_options.push_back(options);
		loaded_profiles.push_back(config->get_value(section, "profile", 0));

		add_export_preset(preset);
		index++;
	}

	// Projects from before profiles existed start with a single one.
	if (!has_profiles && !export_presets.is_empty()) {
		profiles.push_back(EditorExportPreset::create_shared());
		profiles.write[0]->derive_from(export_presets);
	}
	for (int i = 0; i < export_presets.size(); i++) {
		export_presets.write[i]->set_shared(profiles[CLAMP(loaded_profiles[i], 0, profiles.size() - 1)]);
		export_presets.write[i]->override_differences(has_profiles ? &loaded_options[i] : nullptr);
	}

	block_save = false;
}

void EditorExport::update_export_presets() {
	HashMap<StringName, List<EditorExportPlatform::ExportOption>> platform_options;

	if (should_reload_presets) {
		should_reload_presets = false;
		export_presets.clear();
		load_config();
	}

	for (int i = 0; i < export_platforms.size(); i++) {
		Ref<EditorExportPlatform> platform = export_platforms[i];

		bool should_update = should_update_presets;
		should_update |= platform->should_update_export_options();
		for (int j = 0; j < export_plugins.size(); j++) {
			should_update |= export_plugins.write[j]->_should_update_export_options(platform);
		}

		if (should_update) {
			List<EditorExportPlatform::ExportOption> options;
			platform->get_export_options(&options);

			for (int j = 0; j < export_plugins.size(); j++) {
				export_plugins[j]->_get_export_options(platform, &options);
			}

			platform_options[platform->get_name()] = options;
		}
	}
	should_update_presets = false;

	bool export_presets_updated = false;
	for (int i = 0; i < export_presets.size(); i++) {
		Ref<EditorExportPreset> preset = export_presets[i];
		if (platform_options.has(preset->get_platform()->get_name())) {
			export_presets_updated = true;

			bool update_value_overrides = false;
			List<EditorExportPlatform::ExportOption> options(platform_options[preset->get_platform()->get_name()]);

			// Clear the preset properties prior to reloading, keep the values to preserve options from plugins that may be currently disabled.
			preset->properties.clear();
			preset->update_visibility.clear();

			for (const EditorExportPlatform::ExportOption &E : options) {
				StringName option_name = E.option.name;
				preset->properties[option_name] = E.option;
				preset->defaults[option_name] = E.default_value;
				if (!preset->has(option_name)) {
					preset->values[option_name] = E.default_value;
				}
				preset->update_visibility[option_name] = E.update_visibility;
				if (E.update_visibility) {
					update_value_overrides = true;
				}
			}

			if (update_value_overrides) {
				preset->update_value_overrides();
			}
		}
	}

	if (export_presets_updated) {
		_inherit_shared_settings();
		emit_signal(_export_presets_updated);
	}
}

bool EditorExport::poll_export_platforms() {
	bool changed = false;
	for (int i = 0; i < export_platforms.size(); i++) {
		if (export_platforms.write[i]->poll_export()) {
			changed = true;
		}
	}

	return changed;
}

void EditorExport::connect_presets_runnable_updated(const Callable &p_target) {
	connect(_export_presets_runnable_updated, p_target);
}

EditorExport::EditorExport() {
	save_timer = memnew(Timer);
	add_child(save_timer);
	save_timer->set_wait_time(0.8);
	save_timer->set_one_shot(true);
	save_timer->connect("timeout", callable_mp(this, &EditorExport::_save));

	_export_presets_updated = StringName("export_presets_updated", true);
	_export_presets_runnable_updated = StringName("export_presets_runnable_updated", true);

	singleton = this;
	set_process(true);
}
