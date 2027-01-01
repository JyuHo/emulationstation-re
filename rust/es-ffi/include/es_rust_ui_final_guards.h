#pragma once
#ifndef ES_RUST_UI_FINAL_GUARDS_H
#define ES_RUST_UI_FINAL_GUARDS_H

// Part of es_rust.h: the last rules of the pages of the interface that the previous passes left in C++ (metadata list
// values, decorations, folders, keyboard layouts, emulators, updates, settings row values, NetPlay launch choices and
// grid sizes). The rules are in the modules of es-utils; rust/es-ffi/src/ui_final_guards.rs only converts them.

#include "es_rust_settings_page.h"

extern "C"
{
	// The names of a comma list of the metadata page, and the names that ES does not know (es-utils/src/metadata_editor.rs)
	void es_metadata_list_choices(EsText value, EsTexts known, void* context, void (*addKnown)(void* context, size_t index, bool isChosen),
	    void (*addUnknown)(void* context, EsText name));
	void es_metadata_list_value(EsTexts chosen, EsTexts unknown, void* out, EsAppend append);

	// Decoration sets: labels, the chosen entry, the value to keep and the order of the sets (es-utils/src/decorations.rs)
	void es_decoration_label(EsText data, EsText autoLabel, EsText noneLabel, void* out, EsAppend append);
	bool es_decoration_selected(EsText bezel, EsText item, EsText autoLabel, EsText noneLabel);
	EsText es_decoration_saved(EsText selected, EsText autoLabel, EsText noneLabel);   // a part of selected, or a constant
	void es_decoration_order(EsTexts names, void* out, void (*add)(void* out, size_t place));
	void es_decoration_sets(EsTexts roots, EsText system, bool useCache, void* out,
	    void (*add)(void* out, EsText name, EsText path, EsText image));

	// A folder as the settings keep it, with ~/ for the home folder (es-utils/src/path.rs)
	void es_folder_setting(EsText folder, EsText homeWithSlash, void* out, EsAppend append);

	// Keyboard layouts and variants of the system settings (es-utils/src/menu_choices.rs)
	struct EsKeyboardEntry
	{
		EsText code;
		EsText label;
		bool selected;
	};
	void es_keyboard_layouts(EsTexts entries, EsText current, void* out, void (*add)(void* out, const EsKeyboardEntry* entry));
	void es_keyboard_variants(EsTexts entries, EsText selected, bool* noneSelected, void* out, void (*add)(void* out, const EsKeyboardEntry* entry));
	bool es_keyboard_changed(EsText layout, EsText variant, EsText currentLayout, EsText currentVariant);

	// Emulators and options of the features (es-utils/src/menu_choices.rs)
	bool es_emulator_is_retroarch(EsText emulator);
	bool es_emulator_is_standalone_bezel(EsText emulator);
	bool es_feature_decorations_shown(EsText emulator, bool isGlobal, bool (*bezelEnabled)(void));

	// Update channel choices and why an update cannot be installed (es-utils/src/menu_choices.rs, self_update.rs)
	void es_update_channel_choices(EsText current, void* context, void (*add)(void* context, EsRowLabel label, EsText value, bool isChosen));
	enum class EsUpdateBlock : uint8_t
	{
		None,
		NotPackaged,
		NoPackage,
		NeedPkexec,
	};
	EsUpdateBlock es_update_block(EsText platform, bool hasPackage, bool (*canInstall)(EsText platform));

	// Values of the rows of the settings pages (es-utils/src/settings_page.rs)
	bool es_settings_row_bool(bool stored, bool reversed);
	float es_settings_row_number(int32_t stored, int32_t scale);
	int32_t es_settings_row_set_number(float number, int32_t scale);

	// How a game of the NetPlay lobby is started (es-utils/src/netplay_page.rs)
	struct EsNetplayLaunchChoice
	{
		EsText icon;
		EsRowLabel label;
		bool isWatch;
	};
	void es_netplay_launch_choices(void* context, void (*add)(void* context, const EsNetplayLaunchChoice* choice));

	// The grid sizes of the view options (es-utils/src/theme_page.rs)
	void es_theme_grid_sizes(void* out, EsAppend append);
}

#endif   // ES_RUST_UI_FINAL_GUARDS_H
