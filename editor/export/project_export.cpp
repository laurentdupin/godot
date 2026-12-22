/**************************************************************************/
/*  project_export.cpp                                                    */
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

#include "project_export.h"

#include "embedded_export.h"

#include "core/config/project_settings.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "core/version.h"
#include "editor/editor_node.h"
#include "editor/editor_string_names.h"
#include "editor/export/editor_export.h"
#include "editor/export/export_steps.h"
#include "editor/file_system/editor_file_system.h"
#include "editor/gui/editor_file_dialog.h"
#include "editor/import/resource_importer_texture_settings.h"
#include "editor/inspector/editor_properties.h"
#include "editor/settings/editor_settings.h"
#include "editor/settings/project_settings_editor.h"
#include "editor/themes/editor_scale.h"
#include "scene/gui/check_button.h"
#include "scene/gui/line_edit.h"
#include "scene/gui/link_button.h"
#include "scene/gui/margin_container.h"
#include "scene/gui/menu_button.h"
#include "scene/gui/option_button.h"
#include "scene/gui/popup_menu.h"
#include "scene/gui/rich_text_label.h"
#include "scene/gui/scroll_container.h"
#include "scene/gui/spin_box.h"
#include "scene/gui/split_container.h"
#include "scene/gui/tab_container.h"
#include "scene/gui/text_edit.h"
#include "scene/gui/texture_rect.h"
#include "scene/gui/tree.h"
#include "servers/display/display_server.h"

#ifndef ANDROID_ENABLED
#include "editor/export/android_sdk_manager.h"
#endif

#include <zstd.h>

static String get_differences_text(const PackedStringArray &p_platforms) {
	return p_platforms.is_empty() ? String() : vformat(TTR("Different on: %s"), String(", ").join(p_platforms));
}

// Lists the platforms that use another value below each shared setting.
class SharedSettingsInspectorPlugin : public EditorInspectorPlugin {
	GDCLASS(SharedSettingsInspectorPlugin, EditorInspectorPlugin);

public:
	virtual bool can_handle(Object *p_object) override {
		const EditorExportPreset *preset = Object::cast_to<EditorExportPreset>(p_object);
		return preset && preset->is_shared();
	}

	virtual bool parse_property(Object *p_object, const Variant::Type p_type, const String &p_path, const PropertyHint p_hint, const String &p_hint_text, const BitField<PropertyUsageFlags> p_usage, const bool p_wide) override {
		PackedStringArray platforms;
		for (int i = 0; i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
			const Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_preset(i);
			if (preset->get_shared().ptr() == p_object && preset->is_shared_option_different(p_path)) {
				platforms.push_back(EditorExport::get_singleton()->get_platform_label(preset));
			}
		}
		if (platforms.is_empty()) {
			return false;
		}
		EditorProperty *editor = EditorInspectorDefaultPlugin::get_editor_for_property(p_object, p_type, p_path, p_hint, p_hint_text, p_usage, p_wide);
		ERR_FAIL_NULL_V(editor, false);
		Label *differences = memnew(Label);
		differences->set_auto_translate_mode(Node::AUTO_TRANSLATE_MODE_DISABLED);
		differences->set_text(get_differences_text(platforms));
		differences->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_ELLIPSIS);
		differences->set_tooltip_text(differences->get_text());
		differences->set_mouse_filter(Control::MOUSE_FILTER_PASS);
		differences->set_modulate(Color(1, 1, 1, 0.6));
		editor->add_child(differences);
		editor->set_bottom_editor(differences);
		add_property_editor(p_path, editor);
		return true;
	}
};

void ProjectExportTextureFormatError::_on_fix_texture_format_pressed() {
	export_dialog->hide();
	ProjectSettingsEditor *project_settings = EditorNode::get_singleton()->get_project_settings();
	project_settings->set_general_page("rendering/textures");
	project_settings->set_filter(setting_identifier);
	project_settings->popup_project_settings(false);
}

void ProjectExportTextureFormatError::_bind_methods() {
}

void ProjectExportTextureFormatError::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_THEME_CHANGED: {
			texture_format_error_label->add_theme_color_override(SceneStringName(font_color), get_theme_color(SNAME("error_color"), EditorStringName(Editor)));
		} break;
	}
}

void ProjectExportTextureFormatError::show_for_texture_format(const String &p_friendly_name, const String &p_setting_identifier) {
	texture_format_error_label->set_text(vformat(TTR("Target platform requires '%s' texture compression. Enable 'Import %s' to fix."), p_friendly_name, p_friendly_name.replace_char('/', ' ')));
	setting_identifier = p_setting_identifier;
	show();
}

ProjectExportTextureFormatError::ProjectExportTextureFormatError(ProjectExportDialog *p_export_dialog) {
	export_dialog = p_export_dialog;
	// Set up the label.
	texture_format_error_label = memnew(Label);
	texture_format_error_label->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	add_child(texture_format_error_label);
	// Set up the fix button.
	fix_texture_format_button = memnew(LinkButton);
	fix_texture_format_button->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	fix_texture_format_button->set_text(TTRC("Show Project Setting"));
	add_child(fix_texture_format_button);
	fix_texture_format_button->connect(SceneStringName(pressed), callable_mp(this, &ProjectExportTextureFormatError::_on_fix_texture_format_pressed));
}

void ProjectExportDialog::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_VISIBILITY_CHANGED: {
			if (!is_visible()) {
				EditorSettings::get_singleton()->set_project_metadata("dialog_bounds", "export", Rect2(get_position(), get_size()));
				show_script_key->set_pressed(false);
			}
		} break;

		case EditorSettings::NOTIFICATION_EDITOR_SETTINGS_CHANGED: {
			if (EditorSettings::get_singleton()->check_changed_settings_in_group("interface/touchscreen")) {
				main_split->set_touch_dragger_enabled(EDITOR_GET("interface/touchscreen/enable_touch_optimizations"));
			}
		} break;

		case NOTIFICATION_THEME_CHANGED: {
			_script_encryption_key_visibility_changed(show_script_key->is_pressed());
			options_filter->set_right_icon(get_editor_theme_icon(SNAME("Search")));
			duplicate_preset->set_button_icon(presets->get_editor_theme_icon(SNAME("Duplicate")));
			delete_preset->set_button_icon(presets->get_editor_theme_icon(SNAME("Remove")));
			patch_add_btn->set_button_icon(get_editor_theme_icon(SNAME("Add")));

			script_key_error->add_theme_color_override(SceneStringName(font_color), EditorNode::get_singleton()->get_editor_theme()->get_color(SNAME("error_color"), EditorStringName(Editor)));
			export_error->add_theme_color_override(SceneStringName(font_color), EditorNode::get_singleton()->get_editor_theme()->get_color(SNAME("error_color"), EditorStringName(Editor)));
			export_warning->add_theme_color_override(SceneStringName(font_color), EditorNode::get_singleton()->get_editor_theme()->get_color(SNAME("warning_color"), EditorStringName(Editor)));
		} break;

		case NOTIFICATION_TRANSLATION_CHANGED: {
			script_key_error->set_text(String::utf8("•  ") + TTR("Invalid Encryption Key (must be 64 hexadecimal characters long)"));
		} break;

		case NOTIFICATION_READY: {
			duplicate_preset->set_button_icon(presets->get_editor_theme_icon(SNAME("Duplicate")));
			delete_preset->set_button_icon(presets->get_editor_theme_icon(SNAME("Remove")));
			patch_add_btn->set_button_icon(get_editor_theme_icon(SNAME("Add")));
			connect(SceneStringName(confirmed), callable_mp(this, &ProjectExportDialog::_export_pck_zip));
			_update_build_status();
		} break;
	}
}

void ProjectExportDialog::shortcut_input(const Ref<InputEvent> &p_event) {
	const Ref<InputEventKey> &key = p_event;

	if (key.is_valid() && key->is_pressed() && !key->is_echo()) {
		if (ED_IS_SHORTCUT("editor/open_search", p_event)) {
			options_filter->grab_focus();
			options_filter->select_all();
			options_filter->accept_event();
		}
	}
}

void ProjectExportDialog::popup_export() {
	add_preset->get_popup()->clear();
	for (int i = 0; i < EditorExport::get_singleton()->get_export_platform_count(); i++) {
		Ref<EditorExportPlatform> plat = EditorExport::get_singleton()->get_export_platform(i);

		add_preset->get_popup()->add_icon_item(plat->get_logo(), plat->get_name());
	}
	add_preset->get_popup()->add_icon_item(get_editor_theme_icon(SNAME("Tools")), TTR("New Profile"));

	const Variant saved_builds = EditorSettings::get_singleton()->get_project_metadata("export_options", "build_presets", false);
	build_presets.clear();
	if (saved_builds.get_type() == Variant::PACKED_STRING_ARRAY) {
		for (const String &preset_name : PackedStringArray(saved_builds)) {
			build_presets.insert(preset_name);
		}
	} else {
		// Start with the platform that the editor runs on.
		for (int i = 0; i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
			const Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_preset(i);
			if (preset->is_runnable() && preset->get_platform()->get_os_name() == OS::get_singleton()->get_name()) {
				build_presets.insert(preset->get_name());
			}
		}
	}

	_update_presets();
	_update_current_preset(); // Triggers a rescan for templates if newly installed.

	// Restore valid window bounds or pop up at default size.
	Rect2 saved_size = EditorSettings::get_singleton()->get_project_metadata("dialog_bounds", "export", Rect2());
	if (!is_embedded() && saved_size != Rect2()) {
		const Size2 screen = DisplayServer::get_singleton()->screen_get_usable_rect(DisplayServer::get_singleton()->get_screen_from_rect(saved_size)).size;
		if (saved_size.size.width > screen.width || saved_size.size.height > screen.height) {
			saved_size = Rect2(); // It would not fit on the screen.
		}
	}
	if (saved_size != Rect2()) {
		popup(saved_size);
	} else {
		popup_centered_clamped(Size2(900, 500) * EDSCALE, 0.7);
	}
}

void ProjectExportDialog::_add_preset(int p_platform) {
	if (p_platform == EditorExport::get_singleton()->get_export_platform_count()) {
		edited_preset = EditorExport::get_singleton()->add_profile(TTR("Profile"));
		_update_presets();
		_update_current_preset();
		return;
	}

	Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_platform(p_platform)->create_preset();
	ERR_FAIL_COND(preset.is_null());

	Ref<EditorExportPreset> profile = edited_preset;
	if (profile.is_null()) {
		profile = EditorExport::get_singleton()->add_profile(String());
	} else if (!profile->is_shared()) {
		profile = profile->get_shared();
	}
	preset->set_shared(profile);

	preset->set_name(EditorExport::get_singleton()->generate_preset_name(preset));
	if (EditorExport::get_singleton()->get_runnable_preset_for_platform(preset->get_platform()).is_null()) {
		EditorExport::get_singleton()->set_runnable_preset(preset);
	}
	EditorExport::get_singleton()->add_export_preset(preset);
	_update_presets();
	_edit_preset(preset);
}

void ProjectExportDialog::_force_update_current_preset_parameters() {
	// Force the parameters section to refresh its UI.
	parameters->edit(nullptr);
	_update_current_preset();
}

void ProjectExportDialog::_update_current_preset() {
	_edit_preset(edited_preset);
}

TreeItem *ProjectExportDialog::_add_profile_item(const Ref<EditorExportPreset> &p_profile) {
	TreeItem *item = presets->create_item(presets->get_root());
	item->set_text(0, p_profile->get_name().is_empty() ? TTR("Shared Settings") : p_profile->get_name());
	item->set_icon(0, get_editor_theme_icon(SNAME("Tools")));
	item->set_tooltip_text(0, TTR("Settings shared by the platforms below."));
	item->set_metadata(0, p_profile);
	return item;
}

void ProjectExportDialog::_update_presets() {
	updating = true;

	const Vector<Ref<EditorExportPreset>> &profiles = EditorExport::get_singleton()->get_profiles();
	bool found = false;

	presets->clear();
	presets->create_item();
	for (const Ref<EditorExportPreset> &profile : profiles) {
		TreeItem *profile_item = _add_profile_item(profile);
		found = found || profile == edited_preset;

		for (int i = 0; i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
			Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_preset(i);
			if (preset->get_shared() != profile) {
				continue;
			}
			found = found || preset == edited_preset;
			preset->update_files();

			TreeItem *item = presets->create_item(profile_item);
			item->set_cell_mode(0, TreeItem::CELL_MODE_CHECK);
			item->set_editable(0, true);
			item->set_checked(0, build_presets.has(preset->get_name()));
			item->set_text(0, EditorExport::get_singleton()->get_platform_label(preset));
			item->set_icon(0, preset->get_platform()->get_logo());
			item->set_metadata(0, preset);
		}
	}

	settings_vb->set_visible(!profiles.is_empty());
	empty_label->set_visible(profiles.is_empty());

	updating = false;

	if (!found) {
		_edit_preset(profiles.is_empty() ? Ref<EditorExportPreset>() : profiles[0]);
	} else {
		_select_edited_preset();
		_update_build_status();
	}
}

void ProjectExportDialog::_select_edited_preset() {
	if (!presets->get_root()) {
		return;
	}
	for (TreeItem *item = presets->get_root()->get_first_child(); item; item = item->get_next_in_tree()) {
		if (Ref<EditorExportPreset>(item->get_metadata(0)) == edited_preset && !item->is_selected(0)) {
			item->select(0);
		}
	}
}

void ProjectExportDialog::_preset_selected() {
	TreeItem *item = presets->get_selected();
	if (updating || !item) {
		return;
	}
	const Ref<EditorExportPreset> preset = item->get_metadata(0);
	if (preset != edited_preset) {
		_edit_preset(preset);
	}
}

void ProjectExportDialog::_preset_checked() {
	TreeItem *item = presets->get_edited();
	const Ref<EditorExportPreset> preset = item ? Ref<EditorExportPreset>(item->get_metadata(0)) : Ref<EditorExportPreset>();
	if (updating || preset.is_null()) {
		return;
	}
	if (item->is_checked(0)) {
		build_presets.insert(preset->get_name());
	} else {
		build_presets.erase(preset->get_name());
	}
	_save_build_presets();
	_update_build_status();
}

void ProjectExportDialog::_save_build_presets() {
	PackedStringArray names;
	for (const String &preset_name : build_presets) {
		names.push_back(preset_name);
	}
	EditorSettings::get_singleton()->set_project_metadata("export_options", "build_presets", names);
}

void ProjectExportDialog::_build_mode_selected(int p_index) {
	EditorSettings::get_singleton()->set_project_metadata("export_options", "build_debug", p_index == 0);
}

void ProjectExportDialog::_show_all_settings_toggled(bool p_enabled) {
	_update_current_preset();
}

// The page of a platform lists what differs there, unless all settings are requested.
void ProjectExportDialog::_update_visible_settings() {
	const bool is_platform = edited_preset.is_valid() && !edited_preset->is_shared();
	const bool show_all = !is_platform || show_all_settings->is_pressed();
	show_all_settings->set_visible(is_platform);
	advanced_options->set_visible(is_platform && show_all);
	if (is_platform) {
		edited_preset->set_only_differences(!show_all);
	}

	if (!is_platform) {
		shared_info->set_text(TTRC("The platforms of this profile share these settings. Select a platform to see or change what differs there."));
	} else if (show_all) {
		shared_info->set_text(TTRC("Check the box beside a shared setting to change it for this platform only."));
	} else {
		shared_info->set_text(TTRC("Only the settings that differ on this platform are listed. Show all settings to change another one."));
	}

	for (int i = 0; i < EditorExportPreset::SHARED_GROUP_MAX; i++) {
		const int tab = sections->get_tab_idx_from_control(Object::cast_to<Control>(group_contents[i]->get_parent()));
		// Always tell what an export runs.
		const bool tab_visible = show_all || i == EditorExportPreset::SHARED_GROUP_STEPS || edited_preset->is_group_overridden(EditorExportPreset::SharedGroup(i));
		if (!tab_visible && sections->get_current_tab() == tab) {
			sections->set_current_tab(0);
		}
		sections->set_tab_hidden(tab, !tab_visible);
	}
}

void ProjectExportDialog::_group_override_toggled(bool p_overridden, int p_group) {
	if (updating || edited_preset.is_null()) {
		return;
	}
	edited_preset->set_group_overridden(EditorExportPreset::SharedGroup(p_group), p_overridden);
	_update_current_preset();
}

void ProjectExportDialog::_option_override_toggled(const String &p_option, bool p_overridden) {
	ERR_FAIL_COND(edited_preset.is_null());
	edited_preset->set_option_overridden(p_option, p_overridden);
	_update_current_preset();
}

// Tell which platforms cannot be built and why, before the user starts a build.
void ProjectExportDialog::_update_build_status() {
	if (!presets->get_root()) {
		return;
	}
	int selected = 0;
	PackedStringArray problems;
	for (TreeItem *item = presets->get_root()->get_first_child(); item; item = item->get_next_in_tree()) {
		const Ref<EditorExportPreset> preset = item->get_metadata(0);
		if (preset.is_null() || preset->is_shared()) {
			continue;
		}
		bool needs_templates = false;
		String error;
		if (preset->get_platform()->can_export(preset, error, needs_templates)) {
			error = String();
		} else if (error.strip_edges().is_empty()) {
			error = needs_templates ? TTR("This editor has no runtime for this platform.") : TTR("The platform is not set up.");
		}
		error = error.strip_edges();
		item->set_icon(1, error.is_empty() ? Ref<Texture2D>() : get_editor_theme_icon(SNAME("StatusWarning")));
		item->set_tooltip_text(1, error);
		String tooltip = preset->get_name();
		if (preset->is_runnable()) {
			tooltip += " (" + TTR("Runnable") + ")";
		}
		item->set_tooltip_text(0, tooltip + "\n" + (error.is_empty() ? preset->get_export_path() : error));
		if (item->is_checked(0)) {
			selected++;
			if (!error.is_empty()) {
				problems.push_back(vformat("%s: %s", preset->get_name(), error.get_slice("\n", 0)));
			}
		}
	}
	build_button->set_text(selected > 1 ? vformat(TTR("Export %d Platforms..."), selected) : TTR("Export..."));
	build_button->set_disabled(selected == 0 || !problems.is_empty());
	if (selected == 0) {
		build_status->set_text(TTR("Check the platforms to export."));
	} else {
		build_status->set_text(String("\n").join(problems));
	}
	build_status->set_visible(!build_status->get_text().is_empty());
	build_status->add_theme_color_override(SceneStringName(font_color), get_theme_color(selected == 0 ? SNAME("font_disabled_color") : SNAME("error_color"), EditorStringName(Editor)));
}

void ProjectExportDialog::_update_runtime_info(const Ref<EditorExportPreset> &p_preset) {
	const String available = EmbeddedExport::summarize();
	runtime_info->set_visible(!available.is_empty());
	if (available.is_empty()) {
		return;
	}
	const Ref<EditorExportPlatform> platform = p_preset->get_platform();
	const String runtimes = EmbeddedExport::summarize(platform->get_os_name());
	if (runtimes.is_empty()) {
		runtime_info->set_text(vformat(TTR("This editor has no built-in %s runtime. It includes: %s."), platform->get_os_name(), available));
		return;
	}
	runtime_info->set_text(vformat(TTR("Built-in runtimes: %s."), runtimes));
}

void ProjectExportDialog::_edit_preset(const Ref<EditorExportPreset> &p_preset) {
	edited_preset = p_preset;
	const bool is_shared = p_preset.is_valid() && p_preset->is_shared();
	_update_visible_settings();
	name_hbox->set_visible(is_shared);
	export_path->set_visible(!is_shared);
	runnable->set_visible(!is_shared);

	if (p_preset.is_null()) {
		parameters->edit(nullptr);
		presets->deselect_all();
		get_ok_button()->set_disabled(true);
		_update_build_status();
		duplicate_preset->set_disabled(true);
		delete_preset->set_disabled(true);
		patches->clear();
		export_error->hide();
		export_warning->hide();
		runtime_info->hide();
		export_texture_format_error->hide();
		return;
	}

	Ref<EditorExportPreset> current = p_preset;

	updating = true;

	_select_edited_preset();
	_options_filter_changed(options_filter->get_text());
	duplicate_preset->set_disabled(false);
	delete_preset->set_disabled(false);
	get_ok_button()->set_disabled(is_shared);

	if (is_shared) {
		name->set_text(current->get_name());
	} else {
		List<String> extension_list = current->get_platform()->get_binary_extensions(current);
		Vector<String> extension_vector;
		for (const String &extension : extension_list) {
			extension_vector.push_back("*." + extension);
		}

		export_path->get_path_edit()->clear();
		export_path->setup(extension_vector, false, true, false);
		export_path->update_property();
		runnable->set_pressed(current->is_runnable());
	}
	if (parameters->get_edited_object() != current.ptr()) {
		current->update_value_overrides();
	}
	parameters->set_object_class(is_shared ? StringName() : current->get_platform()->get_class_name());
	parameters->edit(current.ptr());

	for (int i = 0; i < EditorExportPreset::SHARED_GROUP_MAX; i++) {
		const bool editable = is_shared || current->is_group_overridden(EditorExportPreset::SharedGroup(i));
		group_overrides[i]->set_visible(!is_shared);

		PackedStringArray platforms;
		for (int j = 0; is_shared && j < EditorExport::get_singleton()->get_export_preset_count(); j++) {
			const Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_preset(j);
			if (preset->get_shared() == current && preset->is_group_different(EditorExportPreset::SharedGroup(i))) {
				platforms.push_back(EditorExport::get_singleton()->get_platform_label(preset));
			}
		}
		group_differences[i]->set_text(get_differences_text(platforms));
		group_differences[i]->set_visible(!platforms.is_empty());
		group_overrides[i]->set_pressed(editable);
		group_contents[i]->set_modulate(editable ? Color(1, 1, 1) : Color(1, 1, 1, 0.5));
		group_contents[i]->set_mouse_behavior_recursive(editable ? Control::MOUSE_BEHAVIOR_INHERITED : Control::MOUSE_BEHAVIOR_DISABLED);
		group_contents[i]->set_focus_behavior_recursive(editable ? Control::FOCUS_BEHAVIOR_INHERITED : Control::FOCUS_BEHAVIOR_DISABLED);
	}

	export_filter->select(current->get_export_filter());
	include_filters->set_text(current->get_include_filter());
	include_label->set_text(_get_resource_export_header(current->get_export_filter()));
	exclude_filters->set_text(current->get_exclude_filter());
	unchanged_filters->set_text(current->get_unchanged_filter());
	// Setting the same text would move the caret.
	if (scripts_before->get_text() != current->get_scripts_before()) {
		scripts_before->set_text(current->get_scripts_before());
	}
	if (scripts_after->get_text() != current->get_scripts_after()) {
		scripts_after->set_text(current->get_scripts_after());
	}
	_update_steps();
	server_strip_message->set_visible(current->get_export_filter() == EditorExportPreset::EXPORT_CUSTOMIZED);

	bool patch_delta_encoding_enabled = current->is_patch_delta_encoding_enabled();
	patch_delta_encoding->set_pressed(patch_delta_encoding_enabled);
	patch_delta_zstd_level->set_editable(patch_delta_encoding_enabled);
	patch_delta_zstd_level->set_value(current->get_patch_delta_zstd_level());
	patch_delta_min_reduction->set_editable(patch_delta_encoding_enabled);
	patch_delta_min_reduction->set_value(current->get_patch_delta_min_reduction() * 100);
	patch_delta_include_filter->set_editable(patch_delta_encoding_enabled);
	patch_delta_exclude_filter->set_editable(patch_delta_encoding_enabled);
	if (!updating_patch_delta_filters) {
		patch_delta_include_filter->set_text(current->get_patch_delta_include_filter());
		patch_delta_exclude_filter->set_text(current->get_patch_delta_exclude_filter());
	}

	patches->clear();
	TreeItem *patch_root = patches->create_item();
	Vector<String> patch_list = current->get_patches();
	for (int i = 0; i < patch_list.size(); i++) {
		TreeItem *patch = patches->create_item(patch_root);
		const String &patch_path = patch_list[i];
		patch->set_cell_mode(0, TreeItem::CELL_MODE_STRING);
		patch->set_editable(0, true);
		patch->set_text(0, patch_path.get_file());
		patch->set_tooltip_text(0, patch_path);
		patch->set_metadata(0, i);
		patch->add_button(0, get_editor_theme_icon(SNAME("Remove")), 0);
		patch->add_button(0, get_editor_theme_icon(SNAME("FileBrowse")), 1);
	}

	_fill_resource_tree();

	bool needs_templates;
	String error;
	if (is_shared) {
		export_error->hide();
		export_warning->hide();
#ifndef ANDROID_ENABLED
		android_sdk_error_container->hide();
#endif
	} else if (!current->get_platform()->can_export(current, error, needs_templates)) {
		if (!error.is_empty()) {
			Vector<String> items = error.split("\n", false);
			error = "";
			for (int i = 0; i < items.size(); i++) {
				if (i > 0) {
					error += "\n";
				}
				error += " - " + items[i];
			}

			export_error->set_text(error);
			export_error->show();
		} else {
			export_error->hide();
		}

#ifndef ANDROID_ENABLED
		if (current->get_platform()->is_class("EditorExportPlatformAndroid") && !(AndroidSDKManager::is_android_sdk_setup() && AndroidSDKManager::is_java_sdk_setup())) {
			if (!AndroidSDKManager::is_java_sdk_setup() && !AndroidSDKManager::is_android_sdk_setup()) {
				setup_android_java_sdk->set_text(TTRC("Setup Android Build"));
			} else if (!AndroidSDKManager::is_java_sdk_setup()) {
				setup_android_java_sdk->set_text(TTRC("Setup Java SDK"));
			} else if (!AndroidSDKManager::is_android_sdk_setup()) {
				setup_android_java_sdk->set_text(TTRC("Setup Android SDK"));
			}
			android_sdk_error_container->show();
		} else {
			android_sdk_error_container->hide();
		}
#endif

		export_warning->hide();
	} else {
		if (error != String()) {
			Vector<String> items = error.split("\n", false);
			error = "";
			for (int i = 0; i < items.size(); i++) {
				if (i > 0) {
					error += "\n";
				}
				error += " - " + items[i];
			}
			export_warning->set_text(error);
			export_warning->show();
		} else {
			export_warning->hide();
		}

		export_error->hide();
#ifndef ANDROID_ENABLED
		android_sdk_error_container->hide();
#endif
	}

	if (is_shared) {
		runtime_info->hide();
	} else {
		_update_runtime_info(current);
	}

	custom_features->set_text(current->get_custom_features());
	_update_feature_list();
	_update_build_status();
	child_controls_changed();

	if ((feature_set.has("s3tc") || feature_set.has("bptc")) && !ResourceImporterTextureSettings::should_import_s3tc_bptc()) {
		export_texture_format_error->show_for_texture_format("S3TC/BPTC", "rendering/textures/vram_compression/import_s3tc_bptc");
	} else if ((feature_set.has("etc2") || feature_set.has("astc")) && !ResourceImporterTextureSettings::should_import_etc2_astc()) {
		export_texture_format_error->show_for_texture_format("ETC2/ASTC", "rendering/textures/vram_compression/import_etc2_astc");
	} else {
		export_texture_format_error->hide();
	}

	String enc_in_filters_str = current->get_enc_in_filters_str();
	String enc_ex_filters_str = current->get_enc_ex_filters_str();
	if (!updating_enc_filters) {
		enc_in_filters->set_text(enc_in_filters_str);
		enc_ex_filters->set_text(enc_ex_filters_str);
	}

	bool enc_pck_mode = current->get_enc_pck();
	enc_pck->set_pressed(enc_pck_mode);

	uint64_t seed = current->get_seed();
	if (!updating_seed) {
		seed_input->set_text(itos(seed));
	}

	enc_directory->set_disabled(!enc_pck_mode);
	enc_in_filters->set_editable(enc_pck_mode);
	enc_ex_filters->set_editable(enc_pck_mode);
	script_key->set_editable(enc_pck_mode);
	show_script_key->set_disabled(!enc_pck_mode);
	seed_input->set_editable(enc_pck_mode);

	bool enc_directory_mode = current->get_enc_directory();
	enc_directory->set_pressed(enc_directory_mode);

	String key = current->get_script_encryption_key();
	if (!updating_script_key) {
		script_key->set_text(key);
	}
	if (enc_pck_mode) {
		script_key->set_editable(true);

		bool key_valid = _validate_script_encryption_key(key);
		if (key_valid) {
			script_key_error->hide();
		} else {
			script_key_error->show();
		}
	} else {
		script_key->set_editable(false);
		script_key_error->hide();
	}

	int script_export_mode = int(current->get_script_export_mode());
	script_mode->select(script_export_mode);

	updating = false;
}

void ProjectExportDialog::_update_feature_list() {
	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	List<String> features_list;

	if (!current->is_shared()) {
		current->get_platform()->get_platform_features(&features_list);
		current->get_platform()->get_preset_features(current, &features_list);
	}

	String custom = current->get_custom_features();
	Vector<String> custom_list = custom.split(",");
	for (int i = 0; i < custom_list.size(); i++) {
		String f = custom_list[i].strip_edges();
		if (!f.is_empty()) {
			features_list.push_back(f);
		}
	}

	feature_set.clear();
	for (const String &E : features_list) {
		feature_set.insert(E);
	}

#ifdef REAL_T_IS_DOUBLE
	feature_set.insert("double");
#else
	feature_set.insert("single");
#endif // REAL_T_IS_DOUBLE

	custom_feature_display->clear();
	String text;
	bool first = true;
	for (const String &E : feature_set) {
		if (!first) {
			text += ", ";
		} else {
			first = false;
		}
		text += E;
	}
	custom_feature_display->add_text(text);
}

void ProjectExportDialog::_custom_features_changed(const String &p_text) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_custom_features(p_text);
	_update_feature_list();
}

void ProjectExportDialog::_tab_changed(int) {
	_update_feature_list();
}

void ProjectExportDialog::_update_parameters(const String &p_edited_property) {
	_update_current_preset();
}

void ProjectExportDialog::_advanced_options_pressed() {
	if (updating) {
		return;
	}
	EditorSettings::get_singleton()->set_setting("_export_preset_advanced_mode", advanced_options->is_pressed());
	EditorSettings::get_singleton()->save();

	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_valid()) {
		current->notify_property_list_changed();
	}
	_update_presets();
}

#ifndef ANDROID_ENABLED
void ProjectExportDialog::_update_android_sdk_error_container() {
	if (android_sdk_error_container->is_visible() && (AndroidSDKManager::is_android_sdk_setup() || AndroidSDKManager::is_java_sdk_setup())) {
		_update_current_preset();
	}
}
#endif

void ProjectExportDialog::_options_filter_changed(const String &p_filter) {
	const bool search_active = !p_filter.is_empty();
	advanced_options->set_disabled(search_active);
	if (search_active) {
		advanced_options->set_pressed_no_signal(true);
		advanced_options->set_tooltip_text(TTRC("Advanced settings are always shown when searching."));
	} else {
		advanced_options->set_pressed_no_signal(EDITOR_GET("_export_preset_advanced_mode"));
		advanced_options->set_tooltip_text("");
	}

	if (edited_preset.is_valid()) {
		edited_preset->set_options_search_active(search_active);
	}
}

void ProjectExportDialog::_runnable_pressed() {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	if (runnable->is_pressed()) {
		EditorExport::get_singleton()->set_runnable_preset(current);
	} else {
		EditorExport::get_singleton()->unset_runnable_preset(current);
	}

	_update_presets();
}

void ProjectExportDialog::_name_changed(const String &p_string) {
	if (updating || edited_preset.is_null() || !edited_preset->is_shared() || p_string.strip_edges() == edited_preset->get_name()) {
		return;
	}

	// The checked platforms are remembered by name.
	Vector<Ref<EditorExportPreset>> selected;
	for (int i = 0; i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
		const Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_preset(i);
		if (build_presets.has(preset->get_name())) {
			selected.push_back(preset);
		}
	}
	EditorExport::get_singleton()->set_profile_name(edited_preset, p_string.strip_edges());
	build_presets.clear();
	for (const Ref<EditorExportPreset> &preset : selected) {
		build_presets.insert(preset->get_name());
	}
	_save_build_presets();
	_update_presets();
}

void ProjectExportDialog::_name_editing_finished() {
	if (updating) {
		return;
	}

	_name_changed(name->get_text());
}

void ProjectExportDialog::set_export_path(const String &p_value) {
	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_export_path(p_value);
}

String ProjectExportDialog::get_export_path() {
	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND_V(current.is_null(), String(""));

	return current->get_export_path();
}

Ref<EditorExportPreset> ProjectExportDialog::get_current_preset() const {
	return edited_preset;
}

void ProjectExportDialog::_export_path_changed(const StringName &p_property, const Variant &p_value, const String &p_field, bool p_changing) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_export_path(p_value);
	_update_presets();
}

void ProjectExportDialog::_enc_filters_changed(const String &p_filters) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_enc_in_filters_str(enc_in_filters->get_text());
	current->set_enc_ex_filters_str(enc_ex_filters->get_text());

	updating_enc_filters = true;
	_update_current_preset();
	updating_enc_filters = false;
}

void ProjectExportDialog::_open_key_help_link() {
	OS::get_singleton()->shell_open(vformat("%s/engine_details/development/compiling/compiling_with_script_encryption_key.html", GODOT_VERSION_DOCS_URL));
}

void ProjectExportDialog::_enc_pck_changed(bool p_pressed) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_enc_pck(p_pressed);
	enc_directory->set_disabled(!p_pressed);
	enc_in_filters->set_editable(p_pressed);
	enc_ex_filters->set_editable(p_pressed);
	script_key->set_editable(p_pressed);
	show_script_key->set_disabled(!p_pressed);
	if (!p_pressed) {
		show_script_key->set_pressed(false);
	}

	_update_current_preset();
}

void ProjectExportDialog::_seed_input_changed(const String &p_text) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_seed(seed_input->get_text().to_int());

	updating_seed = true;
	_update_current_preset();
	updating_seed = false;
}

void ProjectExportDialog::_enc_directory_changed(bool p_pressed) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_enc_directory(p_pressed);

	_update_current_preset();
}

void ProjectExportDialog::_script_encryption_key_changed(const String &p_key) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_script_encryption_key(p_key);

	updating_script_key = true;
	_update_current_preset();
	updating_script_key = false;
}

void ProjectExportDialog::_script_encryption_key_visibility_changed(bool p_visible) {
	show_script_key->set_button_icon(get_editor_theme_icon(p_visible ? SNAME("GuiVisibilityVisible") : SNAME("GuiVisibilityHidden")));
	show_script_key->set_tooltip_text(p_visible ? TTRC("Hide encryption key") : TTRC("Show encryption key"));
	script_key->set_secret(!p_visible);
}

bool ProjectExportDialog::_validate_script_encryption_key(const String &p_key) {
	bool is_valid = false;

	if (!p_key.is_empty() && p_key.is_valid_hex_number(false) && p_key.length() == 64) {
		is_valid = true;
	}
	return is_valid;
}

void ProjectExportDialog::_script_export_mode_changed(EditorExportPreset::ScriptExportMode p_mode) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_script_export_mode(p_mode);

	_update_current_preset();
}

void ProjectExportDialog::_duplicate_preset() {
	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_null()) {
		return;
	}

	if (current->is_shared()) {
		current = EditorExport::get_singleton()->duplicate_profile(current);
	} else {
		current = EditorExport::get_singleton()->duplicate_preset(current, current->get_shared());
	}
	edited_preset = current;
	_update_presets();
	_update_current_preset();
}

void ProjectExportDialog::_delete_preset() {
	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_null()) {
		return;
	}

	if (current->is_shared()) {
		delete_confirm->set_text(vformat(TTR("Delete '%s' and all of its platforms?"), presets->get_selected() ? presets->get_selected()->get_text(0) : current->get_name()));
	} else {
		delete_confirm->set_text(vformat(TTR("Delete preset '%s'?"), current->get_name()));
	}
	delete_confirm->popup_centered();
}

void ProjectExportDialog::_delete_preset_confirm() {
	const Ref<EditorExportPreset> removed = edited_preset;
	ERR_FAIL_COND(removed.is_null());
	if (removed->is_shared()) {
		EditorExport::get_singleton()->remove_profile(removed);
		edited_preset.unref();
	} else {
		EditorExport::get_singleton()->remove_export_preset(EditorExport::get_singleton()->find_export_preset(removed));
		edited_preset = removed->get_shared();
	}

	const HashSet<String> selected(build_presets);
	build_presets.clear();
	for (int i = 0; i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
		const String preset_name = EditorExport::get_singleton()->get_export_preset(i)->get_name();
		if (selected.has(preset_name)) {
			build_presets.insert(preset_name);
		}
	}
	_save_build_presets();
	_update_presets();
	_update_current_preset();
}

// Returns where to insert a dragged preset, or -1. Platforms stay in their profile.
int ProjectExportDialog::_get_drop_position(const Point2 &p_point, int p_from) const {
	const bool by_keyboard = p_point == Vector2(Math::INF, Math::INF);
	const TreeItem *item = by_keyboard ? presets->get_selected() : presets->get_item_at_position(p_point);
	const Ref<EditorExportPreset> target = item ? Ref<EditorExportPreset>(item->get_metadata(0)) : Ref<EditorExportPreset>();
	const Ref<EditorExportPreset> dragged = EditorExport::get_singleton()->get_export_preset(p_from);
	if (target.is_null() || dragged.is_null() || target->is_shared() || target->get_shared() != dragged->get_shared()) {
		return -1;
	}
	const bool below = by_keyboard || presets->get_drop_section_at_position(p_point) > 0;
	return EditorExport::get_singleton()->find_export_preset(target) + (below ? 1 : 0);
}

Variant ProjectExportDialog::get_drag_data_fw(const Point2 &p_point, Control *p_from) {
	if (p_from == presets) {
		TreeItem *item = (p_point == Vector2(Math::INF, Math::INF)) ? presets->get_selected() : presets->get_item_at_position(p_point);
		const Ref<EditorExportPreset> preset = item ? Ref<EditorExportPreset>(item->get_metadata(0)) : Ref<EditorExportPreset>();

		if (preset.is_valid() && !preset->is_shared()) {
			Dictionary d;
			d["type"] = "export_preset";
			d["preset"] = EditorExport::get_singleton()->find_export_preset(preset);

			HBoxContainer *drag = memnew(HBoxContainer);
			TextureRect *tr = memnew(TextureRect);
			tr->set_texture(item->get_icon(0));
			drag->add_child(tr);
			Label *label = memnew(Label);
			label->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
			label->set_text(item->get_text(0));
			label->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED); // Don't translate user input.
			drag->add_child(label);

			presets->set_drag_preview(drag);

			return d;
		}
	} else if (p_from == patches) {
		TreeItem *item = (p_point == Vector2(Math::INF, Math::INF)) ? patches->get_selected() : patches->get_item_at_position(p_point);

		if (item) {
			int item_metadata = item->get_metadata(0);
			Dictionary d;
			d["type"] = "export_patch";
			d["patch"] = item_metadata;

			Label *label = memnew(Label);
			label->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
			label->set_text(item->get_text(0));
			patches->set_drag_preview(label);

			return d;
		}
	}
	return Variant();
}

bool ProjectExportDialog::can_drop_data_fw(const Point2 &p_point, const Variant &p_data, Control *p_from) const {
	if (p_from == presets) {
		Dictionary d = p_data;
		if (!d.has("type") || String(d["type"]) != "export_preset") {
			return false;
		}

		presets->set_drop_mode_flags(Tree::DROP_MODE_INBETWEEN);
		if (_get_drop_position(p_point, d["preset"]) < 0) {
			return false;
		}
	} else if (p_from == patches) {
		Dictionary d = p_data;
		if (d.get("type", "") != "export_patch") {
			return false;
		}

		TreeItem *item = (p_point == Vector2(Math::INF, Math::INF)) ? patches->get_selected() : patches->get_item_at_position(p_point);
		if (!item) {
			return false;
		}

		patches->set_drop_mode_flags(Tree::DROP_MODE_INBETWEEN);
	}

	return true;
}

void ProjectExportDialog::drop_data_fw(const Point2 &p_point, const Variant &p_data, Control *p_from) {
	if (p_from == presets) {
		Dictionary d = p_data;
		int from_pos = d["preset"];

		int to_pos = _get_drop_position(p_point, from_pos);
		if (to_pos < 0) {
			return;
		}
		if (to_pos > from_pos) {
			to_pos--;
		}
		if (to_pos == from_pos) {
			return;
		}

		Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_preset(from_pos);
		EditorExport::get_singleton()->remove_export_preset(from_pos);
		EditorExport::get_singleton()->add_export_preset(preset, to_pos);

		_update_presets();
		_edit_preset(preset);
	} else if (p_from == patches) {
		Dictionary d = p_data;
		int from_pos = d["patch"];

		TreeItem *item = (p_point == Vector2(Math::INF, Math::INF)) ? patches->get_selected() : patches->get_item_at_position(p_point);
		if (!item) {
			return;
		}

		int to_pos = item->get_metadata(0);

		int pos = -1;
		if (p_point == Vector2(Math::INF, Math::INF)) {
			pos = patches->get_drop_section_at_position(patches->get_item_rect(item).position);
		} else {
			pos = patches->get_drop_section_at_position(p_point);
		}
		if (pos > 0) {
			to_pos++;
		}

		if (to_pos > from_pos) {
			to_pos--;
		}

		Ref<EditorExportPreset> preset = get_current_preset();
		String patch = preset->get_patch(from_pos);
		preset->remove_patch(from_pos);
		preset->add_patch(patch, to_pos);

		_update_current_preset();
	}
}

void ProjectExportDialog::_export_type_changed(int p_which) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_null()) {
		return;
	}

	EditorExportPreset::ExportFilter filter_type = (EditorExportPreset::ExportFilter)p_which;
	current->set_export_filter(filter_type);
	current->set_dedicated_server(filter_type == EditorExportPreset::EXPORT_CUSTOMIZED);
	server_strip_message->set_visible(filter_type == EditorExportPreset::EXPORT_CUSTOMIZED);

	// Default to stripping everything when first switching to server build.
	if (filter_type == EditorExportPreset::EXPORT_CUSTOMIZED && current->get_customized_files_count() == 0) {
		current->set_file_export_mode("res://", EditorExportPreset::MODE_FILE_STRIP);
	}
	include_label->set_text(_get_resource_export_header(current->get_export_filter()));

	updating = true;
	_fill_resource_tree();
	updating = false;
}

String ProjectExportDialog::_get_resource_export_header(EditorExportPreset::ExportFilter p_filter) const {
	switch (p_filter) {
		case EditorExportPreset::EXCLUDE_SELECTED_RESOURCES:
			return TTRC("Resources to exclude:");
		case EditorExportPreset::EXPORT_CUSTOMIZED:
			return TTRC("Resources to override export behavior:");
		default:
			return TTRC("Resources to export:");
	}
}

void ProjectExportDialog::_filter_changed(const String &p_filter) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_null()) {
		return;
	}

	current->set_include_filter(include_filters->get_text());
	current->set_exclude_filter(exclude_filters->get_text());
	current->set_unchanged_filter(unchanged_filters->get_text());
}

void ProjectExportDialog::_scripts_changed() {
	Ref<EditorExportPreset> current = get_current_preset();
	if (updating || current.is_null()) {
		return;
	}
	current->set_scripts_before(scripts_before->get_text());
	current->set_scripts_after(scripts_after->get_text());
	_update_steps();
}

// Plugins of add-ons run too, but nothing else in this window shows them.
void ProjectExportDialog::_update_steps() {
	const Ref<EditorExportPreset> current = get_current_preset();
	PackedStringArray plugins;
	for (int i = 0; current.is_valid() && i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
		const Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_preset(i);
		if (preset != current && preset->get_shared() != current) {
			continue;
		}
		for (const String &plugin : ExportSteps::get_plugins(preset)) {
			if (!plugins.has(plugin)) {
				plugins.push_back(plugin);
			}
		}
	}
	steps_plugins->set_text(vformat(TTR("Export plugins that also run: %s"), String(", ").join(plugins)));
	steps_plugins->set_visible(!plugins.is_empty());
}

void ProjectExportDialog::_fill_resource_tree() {
	include_files->clear();
	include_label->hide();
	include_margin->hide();

	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_null()) {
		return;
	}

	EditorExportPreset::ExportFilter f = current->get_export_filter();

	if (f == EditorExportPreset::EXPORT_ALL_RESOURCES) {
		return;
	}

	TreeItem *root = include_files->create_item();

	if (f == EditorExportPreset::EXPORT_CUSTOMIZED) {
		include_files->set_columns(2);
		include_files->set_column_expand(1, false);
		include_files->set_column_custom_minimum_width(1, 250 * EDSCALE);
	} else {
		include_files->set_columns(1);
	}

	include_label->show();
	include_margin->show();

	_fill_tree(EditorFileSystem::get_singleton()->get_filesystem(), root, current, f);

	if (f == EditorExportPreset::EXPORT_CUSTOMIZED) {
		_propagate_file_export_mode(include_files->get_root(), EditorExportPreset::MODE_FILE_NOT_CUSTOMIZED);
	}
}

void ProjectExportDialog::_setup_item_for_file_mode(TreeItem *p_item, EditorExportPreset::FileExportMode p_mode) {
	if (p_mode == EditorExportPreset::MODE_FILE_NOT_CUSTOMIZED) {
		p_item->set_checked(0, false);
		p_item->set_cell_mode(1, TreeItem::CELL_MODE_STRING);
		p_item->set_editable(1, false);
		p_item->set_selectable(1, false);
		p_item->set_custom_color(1, get_theme_color(SNAME("font_disabled_color"), EditorStringName(Editor)));
	} else {
		p_item->set_checked(0, true);
		p_item->set_cell_mode(1, TreeItem::CELL_MODE_CUSTOM);
		p_item->set_editable(1, true);
		p_item->set_selectable(1, true);
		p_item->clear_custom_color(1);
	}
	p_item->set_metadata(1, p_mode);
}

bool ProjectExportDialog::_fill_tree(EditorFileSystemDirectory *p_dir, TreeItem *p_item, Ref<EditorExportPreset> &current, EditorExportPreset::ExportFilter p_export_filter) {
	p_item->set_cell_mode(0, TreeItem::CELL_MODE_CHECK);
	p_item->set_icon(0, presets->get_theme_icon(SNAME("folder"), SNAME("FileDialog")));
	p_item->set_text(0, p_dir->get_name() + "/");
	p_item->set_editable(0, true);
	p_item->set_metadata(0, p_dir->get_path());

	if (p_export_filter == EditorExportPreset::EXPORT_CUSTOMIZED) {
		_setup_item_for_file_mode(p_item, current->get_file_export_mode(p_dir->get_path()));
	}

	bool used = false;
	for (int i = 0; i < p_dir->get_subdir_count(); i++) {
		TreeItem *subdir = include_files->create_item(p_item);
		if (_fill_tree(p_dir->get_subdir(i), subdir, current, p_export_filter)) {
			used = true;
		} else {
			memdelete(subdir);
		}
	}

	for (int i = 0; i < p_dir->get_file_count(); i++) {
		String type = p_dir->get_file_type(i);
		if (p_export_filter == EditorExportPreset::EXPORT_SELECTED_SCENES && type != "PackedScene") {
			continue;
		}
		if (type == "TextFile" || type == "OtherFile") {
			continue;
		}

		TreeItem *file = include_files->create_item(p_item);
		file->set_cell_mode(0, TreeItem::CELL_MODE_CHECK);
		file->set_text(0, p_dir->get_file(i));

		String path = p_dir->get_file_path(i);

		Ref<Texture2D> icon;
		if (!type.is_empty()) {
			icon = EditorNode::get_singleton()->get_class_icon(type);
		}
		if (icon.is_null()) {
			icon = get_editor_theme_icon(SNAME("File"));
		}
		file->set_icon(0, icon);
		file->set_editable(0, true);
		file->set_metadata(0, path);

		if (p_export_filter == EditorExportPreset::EXPORT_CUSTOMIZED) {
			_setup_item_for_file_mode(file, current->get_file_export_mode(path));
		} else {
			file->set_checked(0, current->has_export_file(path));
			file->propagate_check(0);
		}

		used = true;
	}
	return used;
}

void ProjectExportDialog::_propagate_file_export_mode(TreeItem *p_item, EditorExportPreset::FileExportMode p_inherited_export_mode) {
	EditorExportPreset::FileExportMode file_export_mode = (EditorExportPreset::FileExportMode)(int)p_item->get_metadata(1);
	bool is_inherited = false;
	if (file_export_mode == EditorExportPreset::MODE_FILE_NOT_CUSTOMIZED) {
		file_export_mode = p_inherited_export_mode;
		is_inherited = true;
	}

	if (file_export_mode == EditorExportPreset::MODE_FILE_NOT_CUSTOMIZED) {
		p_item->set_text(1, "");
	} else {
		String text = file_mode_popup->get_item_text(file_mode_popup->get_item_index(file_export_mode));
		if (is_inherited) {
			text += " " + TTR("(Inherited)");
		}
		p_item->set_text(1, text);
	}

	for (int i = 0; i < p_item->get_child_count(); i++) {
		_propagate_file_export_mode(p_item->get_child(i), file_export_mode);
	}
}

void ProjectExportDialog::_tree_changed() {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_null()) {
		return;
	}

	TreeItem *item = include_files->get_edited();
	if (!item) {
		return;
	}

	if (current->get_export_filter() == EditorExportPreset::EXPORT_CUSTOMIZED) {
		EditorExportPreset::FileExportMode file_mode = EditorExportPreset::MODE_FILE_NOT_CUSTOMIZED;
		String path = item->get_metadata(0);

		if (item->is_checked(0)) {
			file_mode = current->get_file_export_mode(path, EditorExportPreset::MODE_FILE_STRIP);
		}

		current->set_file_export_mode(path, file_mode);
		_setup_item_for_file_mode(item, file_mode);
		_propagate_file_export_mode(include_files->get_root(), EditorExportPreset::MODE_FILE_NOT_CUSTOMIZED);
	} else {
		item->propagate_check(0);
	}
}

void ProjectExportDialog::_check_propagated_to_item(Object *p_obj, int column) {
	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_null()) {
		return;
	}
	TreeItem *item = Object::cast_to<TreeItem>(p_obj);
	String path = item->get_metadata(0);
	if (item && !path.ends_with("/")) {
		bool added = item->is_checked(0);
		if (added) {
			current->add_export_file(path);
		} else {
			current->remove_export_file(path);
		}
	}
}

void ProjectExportDialog::_tree_popup_edited(bool p_arrow_clicked) {
	Rect2 bounds = include_files->get_custom_popup_rect();
	bounds.position += get_global_canvas_transform().get_origin();
	bounds.size *= get_global_canvas_transform().get_scale();
	if (!is_embedding_subwindows()) {
		bounds.position += get_position();
	}
	file_mode_popup->popup(bounds);
}

void ProjectExportDialog::_set_file_export_mode(int p_id) {
	Ref<EditorExportPreset> current = get_current_preset();
	if (current.is_null()) {
		return;
	}

	TreeItem *item = include_files->get_edited();
	String path = item->get_metadata(0);

	EditorExportPreset::FileExportMode file_export_mode = (EditorExportPreset::FileExportMode)p_id;
	current->set_file_export_mode(path, file_export_mode);
	item->set_metadata(1, file_export_mode);
	_propagate_file_export_mode(include_files->get_root(), EditorExportPreset::MODE_FILE_NOT_CUSTOMIZED);
}

void ProjectExportDialog::_patch_delta_encoding_changed(bool p_pressed) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_patch_delta_encoding_enabled(p_pressed);

	_update_current_preset();
}

void ProjectExportDialog::_patch_delta_include_filter_changed(const String &p_filter) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_patch_delta_include_filter(patch_delta_include_filter->get_text());

	updating_patch_delta_filters = true;
	_update_current_preset();
	updating_patch_delta_filters = false;
}

void ProjectExportDialog::_patch_delta_exclude_filter_changed(const String &p_filter) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_patch_delta_exclude_filter(patch_delta_exclude_filter->get_text());

	updating_patch_delta_filters = true;
	_update_current_preset();
	updating_patch_delta_filters = false;
}

void ProjectExportDialog::_patch_delta_zstd_level_changed(double p_value) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_patch_delta_zstd_level((int)p_value);

	_update_current_preset();
}

void ProjectExportDialog::_patch_delta_min_reduction_changed(double p_value) {
	if (updating) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	current->set_patch_delta_min_reduction(p_value / 100.0);

	_update_current_preset();
}

void ProjectExportDialog::_patch_tree_button_clicked(Object *p_item, int p_column, int p_id, int p_mouse_button_index) {
	TreeItem *ti = Object::cast_to<TreeItem>(p_item);

	patch_index = ti->get_metadata(0);

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	if (p_id == 0) {
		Vector<String> preset_patches = current->get_patches();
		ERR_FAIL_INDEX(patch_index, preset_patches.size());
		patch_erase->set_text(vformat(TTR("Delete patch '%s' from list?"), preset_patches[patch_index].get_file()));
		patch_erase->popup_centered();
	} else {
		patch_dialog->popup_file_dialog();
	}
}

void ProjectExportDialog::_patch_tree_item_edited() {
	TreeItem *item = patches->get_edited();
	if (!item) {
		return;
	}

	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	int index = item->get_metadata(0);
	String patch_path = item->get_text(0);

	current->set_patch(index, patch_path);
	item->set_tooltip_text(0, patch_path);
}

void ProjectExportDialog::_patch_file_selected(const String &p_path) {
	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	String relative_path = ProjectSettings::get_singleton()->get_resource_path().path_to_file(p_path);

	Vector<String> preset_patches = current->get_patches();
	if (patch_index >= preset_patches.size()) {
		current->add_patch(relative_path);
	} else {
		current->set_patch(patch_index, relative_path);
	}

	_update_current_preset();
}

void ProjectExportDialog::_patch_delete_confirmed() {
	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	Vector<String> preset_patches = current->get_patches();
	if (patch_index < preset_patches.size()) {
		current->remove_patch(patch_index);
		_update_current_preset();
	}
}

void ProjectExportDialog::_patch_add_pack_pressed() {
	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	patch_index = current->get_patches().size();
	patch_dialog->popup_file_dialog();
}

void ProjectExportDialog::_export_pck_zip() {
	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());

	String dir = current->get_export_path().get_base_dir();
	export_pck_zip->set_current_dir(dir);

	export_pck_zip->popup_file_dialog();
}

void ProjectExportDialog::_export_pck_zip_selected(const String &p_path) {
	Ref<EditorExportPreset> current = get_current_preset();
	ERR_FAIL_COND(current.is_null());
	Ref<EditorExportPlatform> platform = current->get_platform();
	ERR_FAIL_COND(platform.is_null());

	const Dictionary &fd_option = export_pck_zip->get_selected_options();
	bool export_debug = fd_option.get(TTRC("Export With Debug"), true);
	bool export_as_patch = fd_option.get(TTRC("Export As Patch"), true);

	EditorSettings::get_singleton()->set_project_metadata("export_options", "export_debug", export_debug);
	EditorSettings::get_singleton()->set_project_metadata("export_options", "export_as_patch", export_as_patch);

	if (p_path.ends_with(".zip")) {
		if (export_as_patch) {
			platform->export_zip_patch(current, export_debug, p_path);
		} else {
			platform->export_zip(current, export_debug, p_path);
		}
	} else if (p_path.ends_with(".pck")) {
		if (export_as_patch) {
			platform->export_pack_patch(current, export_debug, p_path);
		} else {
			platform->export_pack(current, export_debug, p_path);
		}
	} else {
		ERR_FAIL_MSG("Path must end with .pck or .zip");
	}
}

Vector<Ref<EditorExportPreset>> ProjectExportDialog::_get_checked_presets() const {
	Vector<Ref<EditorExportPreset>> checked;
	for (int i = 0; i < EditorExport::get_singleton()->get_export_preset_count(); i++) {
		const Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_export_preset(i);
		if (build_presets.has(preset->get_name())) {
			checked.push_back(preset);
		}
	}
	return checked;
}

// The name used last time, with an extension that the platform accepts.
String ProjectExportDialog::_get_export_file_name(const Ref<EditorExportPreset> &p_preset) const {
	const List<String> extensions = p_preset->get_platform()->get_binary_extensions(p_preset);
	const String file = p_preset->get_export_path().get_file();
	if (!file.is_empty() && (extensions.is_empty() || extensions.find(file.get_extension()))) {
		return file;
	}
	const String name = file.is_empty() ? default_filename : file.get_basename();
	return extensions.is_empty() ? name : name + "." + extensions.front()->get();
}

// Ask for a file when one platform is checked, and for a folder when there are several.
void ProjectExportDialog::_choose_export_location() {
	const Vector<Ref<EditorExportPreset>> checked = _get_checked_presets();
	ERR_FAIL_COND(checked.is_empty());

	export_project->clear_filters();
	String directory;
	if (checked.size() == 1) {
		const Ref<EditorExportPreset> &preset = checked[0];
		const Ref<EditorExportPlatform> platform = preset->get_platform();
		for (const String &extension : platform->get_binary_extensions(preset)) {
			// TRANSLATORS: This is the name of a project export file format. %s will be replaced by the platform name.
			export_project->add_filter("*." + extension, vformat(TTR("%s Export"), platform->get_name()));
		}
		export_project->set_file_mode(EditorFileDialog::FILE_MODE_SAVE_FILE);
		export_project->set_title(vformat(TTR("Export %s"), preset->get_name()));
		directory = preset->get_export_path().get_base_dir();
	} else {
		export_project->set_file_mode(EditorFileDialog::FILE_MODE_OPEN_DIR);
		export_project->set_title(TTR("Export Each Platform to a Subfolder of..."));
		directory = EditorSettings::get_singleton()->get_project_metadata("export_options", "export_folder", "");
	}

	// Start in the last location, or in the closest folder that still exists.
	const String project = ProjectSettings::get_singleton()->globalize_path("res://");
	directory = directory.is_absolute_path() ? directory : project.path_join(directory).simplify_path();
	while (!DirAccess::exists(directory)) {
		const String parent = directory.get_base_dir();
		if (parent == directory || parent.is_empty()) {
			directory = project;
			break;
		}
		directory = parent;
	}
	export_project->set_current_dir(directory);
	if (checked.size() == 1) {
		export_project->set_current_file(_get_export_file_name(checked[0]));
	}
	export_project->popup_file_dialog();
}

void ProjectExportDialog::_export_to_file(const String &p_path) {
	const Vector<Ref<EditorExportPreset>> checked = _get_checked_presets();
	ERR_FAIL_COND(checked.size() != 1);

	// Save this name for use in future exports (but drop the file extension).
	default_filename = p_path.get_file().get_basename();
	EditorSettings::get_singleton()->set_project_metadata("export_options", "default_filename", default_filename);
	checked[0]->set_export_path(p_path);
	_export_checked();
}

void ProjectExportDialog::_export_to_folder(const String &p_path) {
	EditorSettings::get_singleton()->set_project_metadata("export_options", "export_folder", p_path);
	const Vector<Ref<EditorExportPreset>> checked = _get_checked_presets();
	HashMap<String, int> systems;
	for (const Ref<EditorExportPreset> &preset : checked) {
		systems[preset->get_platform()->get_os_name()]++;
	}
	for (const Ref<EditorExportPreset> &preset : checked) {
		// Preset names are unique, so two exports for one system do not overwrite each other.
		const String system = preset->get_platform()->get_os_name();
		const String folder = OS::get_singleton()->get_safe_dir_name(systems[system] == 1 ? system : preset->get_name());
		preset->set_export_path(p_path.path_join(folder).path_join(_get_export_file_name(preset)));
	}
	_export_checked();
}

void ProjectExportDialog::_export_checked() {
	const Vector<Ref<EditorExportPreset>> selected = _get_checked_presets();
	const bool debug = build_mode->get_selected() == 0;
	export_path->update_property();
	_update_build_status();

	exporting = true;
	result_dialog_log->clear();
	{ // Scope for the editor progress, we must free it before showing the dialog at the end.
		EditorProgress ep("export_checked", debug ? TTR("Exporting (Debug)") : TTR("Exporting (Release)"), selected.size(), true);

		for (int i = 0; i < selected.size(); i++) {
			const Ref<EditorExportPreset> &preset = selected[i];
			const Ref<EditorExportPlatform> platform = preset->get_platform();
			if (ep.step(preset->get_name(), i)) {
				result_dialog_log->add_text(TTR("Canceled.") + "\n");
				break;
			}

			const String path = preset->get_export_path();
			const String directory = ProjectSettings::get_singleton()->globalize_path("res://").path_join(path).simplify_path().get_base_dir();
			DirAccess::make_dir_recursive_absolute(path.is_absolute_path() ? path.get_base_dir() : directory);

			platform->clear_messages();
			preset->update_value_overrides();
			const Error err = ExportSteps::export_project(preset, debug, path);
			if (err == ERR_SKIP) {
				result_dialog_log->add_text(TTR("Canceled.") + "\n");
				break;
			}
			const bool failed = err != OK || platform->get_worst_message_type() >= EditorExportPlatform::EXPORT_MESSAGE_ERROR;
			result_dialog_log->push_color(get_theme_color(failed ? SNAME("error_color") : SNAME("success_color"), EditorStringName(Editor)));
			result_dialog_log->add_text(failed ? vformat(TTR("%s: failed."), preset->get_name()) : vformat(TTR("%s: exported to %s."), preset->get_name(), path));
			result_dialog_log->pop();
			result_dialog_log->add_newline();
			platform->fill_log_messages(result_dialog_log, err);
		}
	}
	result_dialog->popup_centered_ratio(0.5);

	exporting = false;
}

// Put a switch above the settings of a tab, which are shared unless overridden.
Control *ProjectExportDialog::_add_shared_tab(Control *p_content, EditorExportPreset::SharedGroup p_group) {
	VBoxContainer *tab = memnew(VBoxContainer);
	tab->set_name(p_content->get_name());

	CheckButton *override_button = memnew(CheckButton);
	override_button->set_text(TTRC("Override Shared Settings"));
	override_button->set_tooltip_text(TTRC("If checked, this platform uses its own settings from this tab instead of the shared ones."));
	override_button->connect(SceneStringName(toggled), callable_mp(this, &ProjectExportDialog::_group_override_toggled).bind(p_group));
	tab->add_child(override_button);
	group_overrides[p_group] = override_button;

	Label *differences = memnew(Label);
	differences->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	differences->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED);
	differences->set_modulate(Color(1, 1, 1, 0.6));
	tab->add_child(differences);
	group_differences[p_group] = differences;

	p_content->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	tab->add_child(p_content);
	group_contents[p_group] = p_content;
	return tab;
}

void ProjectExportDialog::_bind_methods() {
	ClassDB::bind_method("set_export_path", &ProjectExportDialog::set_export_path);
	ClassDB::bind_method("get_export_path", &ProjectExportDialog::get_export_path);
	ClassDB::bind_method("get_current_preset", &ProjectExportDialog::get_current_preset);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "export_path"), "set_export_path", "get_export_path");
}

ProjectExportDialog::ProjectExportDialog() {
	set_title(TTRC("Export"));
	set_flag(FLAG_MAXIMIZE_DISABLED, false);
	set_clamp_to_embedder(true);
	set_process_shortcut_input(true);

	VBoxContainer *main_vb = memnew(VBoxContainer);
	add_child(main_vb);

	main_split = memnew(HSplitContainer);
	main_vb->add_child(main_split);
	main_split->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	main_split->set_touch_dragger_enabled(EDITOR_GET("interface/touchscreen/enable_touch_optimizations"));

	// Presets list.

	VBoxContainer *preset_vb = memnew(VBoxContainer);
	preset_vb->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	preset_vb->set_stretch_ratio(0.35);
	main_split->add_child(preset_vb);

	Label *l = memnew(Label(TTRC("Platforms")));
	l->set_theme_type_variation("HeaderSmall");

	HBoxContainer *preset_hb = memnew(HBoxContainer);
	preset_hb->add_child(l);
	preset_hb->add_spacer();
	preset_vb->add_child(preset_hb);

	add_preset = memnew(MenuButton);
	add_preset->set_text(TTRC("Add..."));
	add_preset->get_popup()->connect("index_pressed", callable_mp(this, &ProjectExportDialog::_add_preset));
	preset_hb->add_child(add_preset);
	MarginContainer *mc = memnew(MarginContainer);
	preset_vb->add_child(mc);
	mc->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	presets = memnew(Tree);
	presets->set_theme_type_variation("TreeSecondary");
	presets->set_hide_root(true);
	presets->set_hide_folding(true);
	presets->set_columns(2);
	presets->set_column_expand(1, false);
	presets->set_column_custom_minimum_width(1, 24 * EDSCALE);
	presets->set_edit_checkbox_cell_only_when_checkbox_is_pressed(true);
	presets->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED);
	presets->set_custom_minimum_size(Size2(0, 200 * EDSCALE));
	SET_DRAG_FORWARDING_GCD(presets, ProjectExportDialog);
	mc->add_child(presets);
	presets->connect(SceneStringName(item_selected), callable_mp(this, &ProjectExportDialog::_preset_selected));
	presets->connect("item_edited", callable_mp(this, &ProjectExportDialog::_preset_checked));

	build_status = memnew(Label);
	build_status->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	build_status->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	build_status->set_custom_minimum_size(Size2(240 * EDSCALE, 0)); // Wrapped text needs a width, or it makes the window very tall.
	build_status->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED);
	preset_vb->add_child(build_status);
	HBoxContainer *build_hb = memnew(HBoxContainer);
	preset_vb->add_child(build_hb);
	build_mode = memnew(OptionButton);
	build_mode->set_accessibility_name(TTRC("Build Mode"));
	build_mode->add_item(TTRC("Debug"));
	build_mode->add_item(TTRC("Release"));
	build_mode->select(EditorSettings::get_singleton()->get_project_metadata("export_options", "build_debug", true) ? 0 : 1);
	build_mode->connect(SceneStringName(item_selected), callable_mp(this, &ProjectExportDialog::_build_mode_selected));
	build_hb->add_child(build_mode);
	build_button = memnew(Button);
	build_button->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	build_button->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED);
	build_button->set_tooltip_text(TTRC("Export the project for every checked platform. Asks where to save it first."));
	build_button->connect(SceneStringName(pressed), callable_mp(this, &ProjectExportDialog::_choose_export_location));
	build_hb->add_child(build_button);
	duplicate_preset = memnew(Button);
	duplicate_preset->set_tooltip_text(TTRC("Duplicate"));
	duplicate_preset->set_flat(true);
	preset_hb->add_child(duplicate_preset);
	duplicate_preset->connect(SceneStringName(pressed), callable_mp(this, &ProjectExportDialog::_duplicate_preset));
	delete_preset = memnew(Button);
	delete_preset->set_tooltip_text(TTRC("Delete"));
	delete_preset->set_flat(true);
	preset_hb->add_child(delete_preset);
	delete_preset->connect(SceneStringName(pressed), callable_mp(this, &ProjectExportDialog::_delete_preset));

	// Preset settings.

	settings_vb = memnew(VBoxContainer);
	settings_vb->hide();
	settings_vb->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	main_split->add_child(settings_vb);

	PanelContainer *panel = memnew(PanelContainer);
	panel->set_theme_type_variation(SNAME("PanelForeground"));
	settings_vb->add_child(panel);

	VBoxContainer *top_settings = memnew(VBoxContainer);
	top_settings->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	panel->add_child(top_settings);

	shared_info = memnew(Label);
	shared_info->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	shared_info->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	shared_info->set_custom_minimum_size(Size2(300 * EDSCALE, 0));

	name_hbox = memnew(HBoxContainer);
	Label *name_label = memnew(Label);
	name_label->set_theme_type_variation("HeaderSmall");
	name_label->set_text(TTRC("Name:"));
	name_hbox->add_child(name_label);
	name = memnew(LineEdit);
	name->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	name->connect(SceneStringName(text_submitted), callable_mp(this, &ProjectExportDialog::_name_changed));
	name->connect(SceneStringName(focus_exited), callable_mp(this, &ProjectExportDialog::_name_editing_finished));
	name->set_placeholder(TTRC("Optional"));
	name->set_tooltip_text(TTRC("Name of this profile. Command line exports use this name followed by the platform, such as \"Demo Windows\"."));
	name_hbox->add_child(name);

	top_settings->add_child(name_hbox);
	top_settings->add_child(shared_info);

	runnable = memnew(CheckButton);
	runnable->set_text(TTRC("Runnable"));
	runnable->set_tooltip_text(TTRC("If checked, the preset will be available for use in remote deploy.\nOnly one preset per platform may be marked as runnable."));
	runnable->connect(SceneStringName(pressed), callable_mp(this, &ProjectExportDialog::_runnable_pressed));

	advanced_options = memnew(CheckButton);
	advanced_options->set_text(TTRC("Advanced Options"));
	advanced_options->set_tooltip_text(TTRC("If checked, the advanced options will be shown."));
	advanced_options->set_pressed(EDITOR_GET("_export_preset_advanced_mode"));
	advanced_options->connect(SceneStringName(pressed), callable_mp(this, &ProjectExportDialog::_advanced_options_pressed));

	HBoxContainer *preset_configs_container = memnew(HBoxContainer);
	preset_configs_container->add_spacer(true);
	show_all_settings = memnew(CheckButton);
	show_all_settings->set_text(TTRC("Show All Settings"));
	show_all_settings->set_tooltip_text(TTRC("If checked, settings that do not differ on this platform are listed too."));
	show_all_settings->connect(SceneStringName(toggled), callable_mp(this, &ProjectExportDialog::_show_all_settings_toggled));
	preset_configs_container->add_child(show_all_settings);

	preset_configs_container->add_child(advanced_options);
	preset_configs_container->add_child(runnable);
	top_settings->add_child(preset_configs_container);

	export_path = memnew(EditorPropertyPath);
	top_settings->add_child(export_path);
	export_path->set_label(TTRC("Export Path"));
	export_path->set_object_and_property(this, "export_path");
	export_path->set_save_mode();
	export_path->connect("property_changed", callable_mp(this, &ProjectExportDialog::_export_path_changed));

	// Subsections.

	sections = memnew(TabContainer);
	sections->set_use_hidden_tabs_for_min_size(true);
	sections->set_theme_type_variation("TabContainerOdd");
	settings_vb->add_child(sections);
	sections->set_v_size_flags(Control::SIZE_EXPAND_FILL);

	// Main preset parameters.

	VBoxContainer *parameters_vb = memnew(VBoxContainer);
	parameters_vb->set_name(TTRC("Options"));
	parameters_vb->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	sections->add_child(parameters_vb);

	options_filter = memnew(LineEdit);
	options_filter->set_placeholder(TTRC("Filter Options"));
	options_filter->set_accessibility_name(TTRC("Filter Options"));
	options_filter->set_clear_button_enabled(true);
	options_filter->set_virtual_keyboard_show_on_focus(false);
	options_filter->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	options_filter->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_options_filter_changed));
	parameters_vb->add_child(options_filter);

	parameters = memnew(EditorInspector);
	parameters->set_mark_unsaved(false);
	parameters->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	parameters->set_use_doc_hints(true);
	parameters->register_text_enter(options_filter);
	parameters->set_use_filter(true);
	parameters_vb->add_child(parameters);
	parameters->connect("property_edited", callable_mp(this, &ProjectExportDialog::_update_parameters));
	Ref<SharedSettingsInspectorPlugin> shared_plugin;
	shared_plugin.instantiate();
	EditorInspector::add_inspector_plugin(shared_plugin);
	parameters->connect("property_toggled", callable_mp(this, &ProjectExportDialog::_option_override_toggled));
	EditorExport::get_singleton()->connect("export_presets_updated", callable_mp(this, &ProjectExportDialog::_force_update_current_preset_parameters));

	// Resources export parameters.

	ScrollContainer *resources_scroll_container = memnew(ScrollContainer);
	resources_scroll_container->set_name(TTRC("Resources"));
	resources_scroll_container->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
	sections->add_child(_add_shared_tab(resources_scroll_container, EditorExportPreset::SHARED_GROUP_RESOURCES));

	VBoxContainer *resources_vb = memnew(VBoxContainer);
	resources_vb->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	resources_vb->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	resources_scroll_container->add_child(resources_vb);

	export_filter = memnew(OptionButton);
	export_filter->set_accessibility_name(TTRC("Export Mode"));
	export_filter->add_item(TTRC("Export all resources in the project"));
	export_filter->add_item(TTRC("Export selected scenes (and dependencies)"));
	export_filter->add_item(TTRC("Export selected resources (and dependencies)"));
	export_filter->add_item(TTRC("Export all resources in the project except resources checked below"));
	export_filter->add_item(TTRC("Export as dedicated server"));
	resources_vb->add_margin_child(TTRC("Export Mode:"), export_filter);
	export_filter->connect(SceneStringName(item_selected), callable_mp(this, &ProjectExportDialog::_export_type_changed));

	include_label = memnew(Label);
	include_label->set_text(TTRC("Resources to export:"));
	resources_vb->add_child(include_label);
	include_margin = memnew(MarginContainer);
	include_margin->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	resources_vb->add_child(include_margin);

	include_files = memnew(Tree);
	include_files->set_custom_minimum_size(Size2(1, 75 * EDSCALE));
	include_files->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED);
	include_files->set_theme_type_variation("TreeSecondary");
	include_margin->add_child(include_files);
	include_files->connect("item_edited", callable_mp(this, &ProjectExportDialog::_tree_changed));
	include_files->connect("check_propagated_to_item", callable_mp(this, &ProjectExportDialog::_check_propagated_to_item));
	include_files->connect("custom_popup_edited", callable_mp(this, &ProjectExportDialog::_tree_popup_edited));

	server_strip_message = memnew(Label);
	server_strip_message->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	server_strip_message->set_visible(false);
	server_strip_message->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	server_strip_message->set_custom_minimum_size(Size2(300 * EDSCALE, 1));
	resources_vb->add_child(server_strip_message);

	{
		LocalVector<StringName> resource_names;
		ClassDB::get_inheriters_from_class("Resource", resource_names);

		PackedStringArray strippable;
		for (const StringName &resource_name : resource_names) {
			if (ClassDB::has_method(resource_name, "create_placeholder", true)) {
				strippable.push_back(resource_name);
			}
		}
		strippable.sort();

		String message = TTRC("\"Strip Visuals\" will replace the following resources with placeholders:") + String(" ");
		message += String(", ").join(strippable);
		server_strip_message->set_text(message);
	}

	file_mode_popup = memnew(PopupMenu);
	add_child(file_mode_popup);
	file_mode_popup->add_item(TTRC("Strip Visuals"), EditorExportPreset::MODE_FILE_STRIP);
	file_mode_popup->add_item(TTRC("Keep"), EditorExportPreset::MODE_FILE_KEEP);
	file_mode_popup->add_item(TTRC("Remove"), EditorExportPreset::MODE_FILE_REMOVE);
	file_mode_popup->connect(SceneStringName(id_pressed), callable_mp(this, &ProjectExportDialog::_set_file_export_mode));

	include_filters = memnew(LineEdit);
	include_filters->set_accessibility_name(TTRC("Include Filters"));
	resources_vb->add_margin_child(
			TTRC("Filters to export non-resource files/folders\n(comma-separated, e.g: *.cfg, *.txt, docs/*)"),
			include_filters);
	include_filters->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_filter_changed));

	exclude_filters = memnew(LineEdit);
	exclude_filters->set_accessibility_name(TTRC("Exclude Filters"));
	resources_vb->add_margin_child(
			TTRC("Filters to exclude files/folders from project\n(comma-separated, e.g: *.cfg, *.txt, docs/*)"),
			exclude_filters);
	exclude_filters->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_filter_changed));

	unchanged_filters = memnew(LineEdit);
	unchanged_filters->set_accessibility_name(TTRC("Unchanged Files"));
	resources_vb->add_margin_child(
			TTRC("Files to export with their original content, also when they are imported\n(comma-separated, e.g: fonts/ui.ttf, icons/*.svg)"),
			unchanged_filters);
	unchanged_filters->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_filter_changed));

	// Patching.

	ScrollContainer *patch_scroll_container = memnew(ScrollContainer);
	patch_scroll_container->set_name(TTRC("Patching"));
	patch_scroll_container->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
	sections->add_child(_add_shared_tab(patch_scroll_container, EditorExportPreset::SHARED_GROUP_PATCHING));

	VBoxContainer *patch_vb = memnew(VBoxContainer);
	patch_vb->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	patch_vb->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	patch_scroll_container->add_child(patch_vb);

	patch_delta_encoding = memnew(CheckButton);
	patch_delta_encoding->connect(SceneStringName(toggled), callable_mp(this, &ProjectExportDialog::_patch_delta_encoding_changed));
	patch_delta_encoding->set_text(TTRC("Enable Delta Encoding"));
	patch_delta_encoding->set_tooltip_text(TTRC("If checked, any change to a file already present in the base packs will be exported as the difference between the old file and the new file.\n"
												"Enabling this comes at the cost of longer export times as well as longer load times for patched resources."));
	patch_vb->add_child(patch_delta_encoding);

	patch_delta_zstd_level = memnew(SpinBox);
	patch_delta_zstd_level->set_min(ZSTD_minCLevel());
	patch_delta_zstd_level->set_max(ZSTD_maxCLevel());
	patch_delta_zstd_level->set_step(1);
	patch_delta_zstd_level->set_tooltip_text(
			vformat(TTR("The Zstandard compression level to use when generating delta-encoded patches.\n"
						"Higher positive levels will reduce patch sizes, at the cost of longer export time, but do not affect the time it takes to apply patches.\n"
						"Negative levels will reduce the time it takes to apply patches, at the cost of worse compression.\n"
						"Levels above 19 require more memory both during export and when applying patches, usually for very little benefit.\n"
						"Level 0 will cause Zstandard to use its default compression level, which is currently level %d."),
					ZSTD_CLEVEL_DEFAULT));
	patch_delta_zstd_level->connect(SceneStringName(value_changed), callable_mp(this, &ProjectExportDialog::_patch_delta_zstd_level_changed));
	patch_vb->add_margin_child(TTRC("Delta Encoding Compression Level"), patch_delta_zstd_level);

	patch_delta_min_reduction = memnew(SpinBox);
	patch_delta_min_reduction->set_min(0.0);
	patch_delta_min_reduction->set_max(100.0);
	patch_delta_min_reduction->set_step(1.0);
	patch_delta_min_reduction->set_format("%s%%");
	patch_delta_min_reduction->set_tooltip_text(TTRC("How much smaller, when compared to the new file, a delta-encoded patch needs to be for it to be exported.\n"
													 "If the patch is not at least this much smaller, the new file will be exported as-is."));
	patch_delta_min_reduction->connect(SceneStringName(value_changed), callable_mp(this, &ProjectExportDialog::_patch_delta_min_reduction_changed));
	patch_vb->add_margin_child(TTRC("Delta Encoding Minimum Size Reduction"), patch_delta_min_reduction);

	patch_delta_include_filter = memnew(LineEdit);
	patch_delta_include_filter->set_accessibility_name(TTRC("Delta Encoding Include Filters"));
	patch_delta_include_filter->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_patch_delta_include_filter_changed));
	patch_vb->add_margin_child(TTRC("Filters to include files/folders from being delta-encoded\n(comma-separated, e.g: *.gdc, scripts/*)"), patch_delta_include_filter);

	patch_delta_exclude_filter = memnew(LineEdit);
	patch_delta_exclude_filter->set_accessibility_name(TTRC("Delta Encoding Exclude Filters"));
	patch_delta_exclude_filter->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_patch_delta_exclude_filter_changed));
	patch_vb->add_margin_child(TTRC("Filters to exclude files/folders from being delta-encoded\n(comma-separated, e.g: *.ctex, textures/*)"), patch_delta_exclude_filter);

	patches = memnew(Tree);
	patches->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	patches->set_custom_minimum_size(Size2(1, 75 * EDSCALE));
	patches->set_hide_root(true);
	patches->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED);
	patches->set_theme_type_variation("TreeSecondary");
	patches->connect("button_clicked", callable_mp(this, &ProjectExportDialog::_patch_tree_button_clicked));
	patches->connect("item_edited", callable_mp(this, &ProjectExportDialog::_patch_tree_item_edited));
	SET_DRAG_FORWARDING_GCD(patches, ProjectExportDialog);
	patches->set_edit_checkbox_cell_only_when_checkbox_is_pressed(true);
	patch_vb->add_margin_child(TTRC("Base Packs:"), patches, true);

	patch_dialog = memnew(EditorFileDialog);
	patch_dialog->add_filter("*.pck", TTRC("Godot Project Pack"));
	patch_dialog->add_filter("*.aab", TTRC("Android App Bundle"));
	patch_dialog->add_filter("*.apk", TTRC("Android Package"));
	patch_dialog->set_access(EditorFileDialog::ACCESS_FILESYSTEM);
	patch_dialog->set_file_mode(EditorFileDialog::FILE_MODE_OPEN_FILE);
	patch_dialog->connect("file_selected", callable_mp(this, &ProjectExportDialog::_patch_file_selected));
	add_child(patch_dialog);

	patch_erase = memnew(ConfirmationDialog);
	patch_erase->set_ok_button_text(TTRC("Delete"));
	patch_erase->connect(SceneStringName(confirmed), callable_mp(this, &ProjectExportDialog::_patch_delete_confirmed));
	add_child(patch_erase);

	patch_add_btn = memnew(Button);
	patch_add_btn->set_text(TTRC("Add Pack"));
	patch_add_btn->set_h_size_flags(Control::SIZE_SHRINK_CENTER);
	patch_add_btn->connect(SceneStringName(pressed), callable_mp(this, &ProjectExportDialog::_patch_add_pack_pressed));
	patch_vb->add_child(patch_add_btn);

	// Feature tags.

	VBoxContainer *feature_vb = memnew(VBoxContainer);
	feature_vb->set_name(TTRC("Features"));
	feature_vb->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	custom_features = memnew(LineEdit);
	custom_features->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_custom_features_changed));
	feature_vb->add_margin_child(TTRC("Custom (comma-separated):"), custom_features);
	custom_feature_display = memnew(RichTextLabel);
	custom_feature_display->set_custom_minimum_size(Size2(1, 75 * EDSCALE));
	custom_feature_display->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	feature_vb->add_margin_child(TTRC("Feature List:"), custom_feature_display, true);
	sections->add_child(_add_shared_tab(feature_vb, EditorExportPreset::SHARED_GROUP_FEATURES));

	// Encryption export parameters.

	ScrollContainer *sec_scroll_container = memnew(ScrollContainer);
	sec_scroll_container->set_name(TTRC("Encryption"));
	sec_scroll_container->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);

	VBoxContainer *sec_vb = memnew(VBoxContainer);
	sec_vb->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	sec_scroll_container->add_child(sec_vb);

	enc_pck = memnew(CheckButton);
	enc_pck->connect(SceneStringName(toggled), callable_mp(this, &ProjectExportDialog::_enc_pck_changed));
	enc_pck->set_text(TTRC("Encrypt Exported PCK"));
	sec_vb->add_child(enc_pck);

	enc_directory = memnew(CheckButton);
	enc_directory->connect(SceneStringName(toggled), callable_mp(this, &ProjectExportDialog::_enc_directory_changed));
	enc_directory->set_text(TTRC("Encrypt Index (File Names and Info)"));
	sec_vb->add_child(enc_directory);

	enc_in_filters = memnew(LineEdit);
	enc_in_filters->set_accessibility_name(TTRC("Include Filters"));
	enc_in_filters->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_enc_filters_changed));
	sec_vb->add_margin_child(
			TTRC("Filters to include files/folders\n(comma-separated, e.g: *.tscn, *.tres, scenes/*)"),
			enc_in_filters);

	enc_ex_filters = memnew(LineEdit);
	enc_ex_filters->set_accessibility_name(TTRC("Exclude Filters"));
	enc_ex_filters->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_enc_filters_changed));
	sec_vb->add_margin_child(
			TTRC("Filters to exclude files/folders\n(comma-separated, e.g: *.ctex, *.import, music/*)"),
			enc_ex_filters);

	script_key = memnew(LineEdit);
	script_key->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	script_key->set_accessibility_name(TTRC("Encryption Key (256-bits as hexadecimal):"));
	script_key->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_script_encryption_key_changed));
	script_key->set_secret(true);

	show_script_key = memnew(Button);
	show_script_key->set_toggle_mode(true);
	show_script_key->connect(SceneStringName(toggled), callable_mp(this, &ProjectExportDialog::_script_encryption_key_visibility_changed));

	HBoxContainer *encryption_hb = memnew(HBoxContainer);
	encryption_hb->add_child(script_key);
	encryption_hb->add_child(show_script_key);

	script_key_error = memnew(Label);
	script_key_error->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	sec_vb->add_margin_child(TTRC("Encryption Key (256-bits as hexadecimal):"), encryption_hb);
	sec_vb->add_child(script_key_error);
	sections->add_child(_add_shared_tab(sec_scroll_container, EditorExportPreset::SHARED_GROUP_ENCRYPTION));

	seed_input = memnew(LineEdit);
	seed_input->set_accessibility_name(TTRC("Initialization vector seed"));
	seed_input->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_seed_input_changed));
	sec_vb->add_margin_child(TTRC("Initialization vector seed"), seed_input);

	Label *sec_info = memnew(Label);
	sec_info->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	sec_info->set_text(TTRC("Note: Encryption key needs to be stored in the binary,\nyou need to build the export templates from source."));
	sec_vb->add_child(sec_info);

	LinkButton *sec_more_info = memnew(LinkButton);
	sec_more_info->set_text(TTRC("More Info..."));
	sec_more_info->connect(SceneStringName(pressed), callable_mp(this, &ProjectExportDialog::_open_key_help_link));
	sec_vb->add_child(sec_more_info);

	// Script export parameters.

	VBoxContainer *script_vb = memnew(VBoxContainer);
	script_vb->set_name(TTRC("Scripts"));

	script_mode = memnew(OptionButton);
	script_mode->set_accessibility_name(TTRC("GDScript Export Mode:"));
	script_vb->add_margin_child(TTRC("GDScript Export Mode:"), script_mode);
	script_mode->add_item(TTRC("Text (easier debugging)"), (int)EditorExportPreset::MODE_SCRIPT_TEXT);
	script_mode->add_item(TTRC("Binary tokens (faster loading)"), (int)EditorExportPreset::MODE_SCRIPT_BINARY_TOKENS);
	script_mode->add_item(TTRC("Compressed binary tokens (smaller files)"), (int)EditorExportPreset::MODE_SCRIPT_BINARY_TOKENS_COMPRESSED);
	script_mode->connect(SceneStringName(item_selected), callable_mp(this, &ProjectExportDialog::_script_export_mode_changed));

	sections->add_child(_add_shared_tab(script_vb, EditorExportPreset::SHARED_GROUP_SCRIPTS));

	// Scripts to run around the export.

	VBoxContainer *steps_vb = memnew(VBoxContainer);
	steps_vb->set_name(TTRC("Export Steps"));
	const auto add_commands = [&](const String &p_label, const String &p_name) {
		TextEdit *edit = memnew(TextEdit);
		edit->set_accessibility_name(p_name);
		edit->set_custom_minimum_size(Size2(0, 90 * EDSCALE));
		edit->set_placeholder("res://tools/script.py {path} --platform {platform}");
		edit->set_tooltip_text(TTRC("Write one command on each line. The export stops when a command fails.\nPython, PowerShell, shell and batch scripts start with their own program.\n\n{path}: the exported file\n{platform}: Windows, Linux, macOS, Android...\n{mode}: debug or release\n{preset}: the name of the preset\n{editor}: this editor\n\nScripts can also read GODOT_EXPORT_PATH, GODOT_EXPORT_PLATFORM, GODOT_EXPORT_MODE and GODOT_EXPORT_PRESET."));
		edit->connect(SceneStringName(text_changed), callable_mp(this, &ProjectExportDialog::_scripts_changed));
		steps_vb->add_margin_child(p_label, edit, true);
		return edit;
	};
	scripts_before = add_commands(TTRC("Run before the export (one command per line):"), TTRC("Run Before the Export"));
	scripts_after = add_commands(TTRC("Run after the export (one command per line):"), TTRC("Run After the Export"));

	Control *steps_tab = _add_shared_tab(steps_vb, EditorExportPreset::SHARED_GROUP_STEPS);
	// Outside of the settings, which are dimmed while they are shared.
	steps_plugins = memnew(Label);
	steps_plugins->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	steps_plugins->set_auto_translate_mode(AUTO_TRANSLATE_MODE_DISABLED);
	steps_plugins->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	steps_plugins->set_custom_minimum_size(Size2(300 * EDSCALE, 0));
	steps_tab->add_child(steps_plugins);
	sections->add_child(steps_tab);

	sections->connect("tab_changed", callable_mp(this, &ProjectExportDialog::_tab_changed));

	// Disable by default.
	duplicate_preset->set_disabled(true);
	delete_preset->set_disabled(true);
	script_key_error->hide();
	parameters->edit(nullptr);

	// Label shown when no presets are present.

	empty_label = memnew(Label(TTRC("No presets found.\nCreate one so that its parameters can be edited here.")));
	empty_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
	empty_label->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
	empty_label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	empty_label->set_clip_text(true); // Necessary to avoid overexpanding the dialog vertically.
	empty_label->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	empty_label->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	empty_label->hide();
	main_split->add_child(empty_label);

	// Deletion dialog.

	delete_confirm = memnew(ConfirmationDialog);
	add_child(delete_confirm);
	delete_confirm->set_ok_button_text(TTRC("Delete"));
	delete_confirm->connect(SceneStringName(confirmed), callable_mp(this, &ProjectExportDialog::_delete_preset_confirm));

	// Export buttons, dialogs and errors.

	set_cancel_button_text(TTRC("Close"));
	set_ok_button_text(TTRC("Export PCK/ZIP..."));
	get_ok_button()->set_tooltip_text(TTRC("Export the project resources as a PCK or ZIP package. This is not a playable build, only the project data without a Godot executable."));
	get_ok_button()->set_disabled(true);

	export_pck_zip = memnew(EditorFileDialog);
	export_pck_zip->add_filter("*.zip", TTRC("ZIP File"));
	export_pck_zip->add_filter("*.pck", TTRC("Godot Project Pack"));
	export_pck_zip->set_access(EditorFileDialog::ACCESS_FILESYSTEM);
	export_pck_zip->set_file_mode(EditorFileDialog::FILE_MODE_SAVE_FILE);
	add_child(export_pck_zip);
	export_pck_zip->connect("file_selected", callable_mp(this, &ProjectExportDialog::_export_pck_zip_selected));

	// Export warnings and errors bottom section.

	export_texture_format_error = memnew(ProjectExportTextureFormatError(this));
	main_vb->add_child(export_texture_format_error);
	export_texture_format_error->hide();

	export_error = memnew(Label);
	export_error->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	main_vb->add_child(export_error);
	export_error->hide();
	export_error->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_WORD_ELLIPSIS);

	export_warning = memnew(Label);
	export_warning->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	main_vb->add_child(export_warning);
	export_warning->hide();
	export_warning->set_text_overrun_behavior(TextServer::OVERRUN_TRIM_WORD_ELLIPSIS);

	runtime_info = memnew(Label);
	runtime_info->set_focus_mode(Control::FOCUS_ACCESSIBILITY);
	runtime_info->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	runtime_info->set_custom_minimum_size(Size2(600 * EDSCALE, 0)); // It is first shown before it has a width, see `build_status`.
	main_vb->add_child(runtime_info);
	runtime_info->hide();

	result_dialog = memnew(AcceptDialog);
	result_dialog->set_title(TTRC("Project Export"));
	result_dialog_log = memnew(RichTextLabel);
	result_dialog_log->set_custom_minimum_size(Size2(300, 80) * EDSCALE);
	result_dialog->add_child(result_dialog_log);

	main_vb->add_child(result_dialog);
	result_dialog->hide();

#ifndef ANDROID_ENABLED
	// Android SDK errors bottom section.
	android_sdk_error_container = memnew(HBoxContainer);
	main_vb->add_child(android_sdk_error_container);
	android_sdk_error_container->hide();

	AndroidSDKManager *android_sdk_manager = memnew(AndroidSDKManager);
	add_child(android_sdk_manager);
	android_sdk_manager->connect("java_sdk_installed", callable_mp(this, &ProjectExportDialog::_update_android_sdk_error_container));
	android_sdk_manager->connect("android_sdk_installed", callable_mp(this, &ProjectExportDialog::_update_android_sdk_error_container));

	setup_android_java_sdk = memnew(LinkButton);
	setup_android_java_sdk->set_v_size_flags(Control::SIZE_SHRINK_CENTER);
	android_sdk_error_container->add_child(setup_android_java_sdk);
	setup_android_java_sdk->connect(SceneStringName(pressed), callable_mp(android_sdk_manager, &AndroidSDKManager::run_setup).bind(Callable(), Callable()));
#endif

	// Export project file dialog.

	export_project = memnew(EditorFileDialog);
	export_project->set_access(EditorFileDialog::ACCESS_FILESYSTEM);
	add_child(export_project);
	export_project->connect("file_selected", callable_mp(this, &ProjectExportDialog::_export_to_file));
	export_project->connect("dir_selected", callable_mp(this, &ProjectExportDialog::_export_to_folder));

	export_pck_zip->add_option(TTRC("Export With Debug"), Vector<String>(), EditorSettings::get_singleton()->get_project_metadata("export_options", "export_debug", true));
	export_pck_zip->add_option(TTRC("Export As Patch"), Vector<String>(), EditorSettings::get_singleton()->get_project_metadata("export_options", "export_as_patch", true));

	set_hide_on_ok(false);

	default_filename = EditorSettings::get_singleton()->get_project_metadata("export_options", "default_filename", "");
	// If no default set, use project name
	if (default_filename.is_empty()) {
		// If no project name defined, use a sane default
		default_filename = GLOBAL_GET("application/config/name");
		if (default_filename.is_empty()) {
			default_filename = "UnnamedProject";
		}
	}
}
