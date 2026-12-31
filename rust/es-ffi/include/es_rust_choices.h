#pragma once
#ifndef ES_RUST_CHOICES_H
#define ES_RUST_CHOICES_H

// Part of es_rust.h: some choices of the menus (es-utils/src/menu_choices.rs), and the games of the NetPlay lobby
// (es-utils/src/netplay_games.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	// A device or a profile of the sound system, as "device<tab>name"
	EsText es_sound_id(EsText line);   // a part of the line
	void es_sound_name(EsText line, void* out, EsAppend append);

	void es_choices_left_out(EsTexts all, EsTexts kept, void* out, EsAppend append);   // those that are not kept, as "a;b"

	// The languages of the system settings: 36 entries in the order of the translation files
	size_t es_language_count();
	bool es_language_at(size_t index, EsText* code, EsText* label, bool* isRtl);
	bool es_language_selected(EsText code, EsText current);

	// The page that indexes the games, for NetPlay, for the achievements, or both
	struct EsIndexed
	{
		bool hasNetplay;
		bool hasAchievements;
		bool hasPlatform;
		bool isOpen;   // the user was in its list of games
	};
	enum class EsIndexRow : uint8_t
	{
		Hidden,
		Shown,
		Checked,
	};
	EsIndexRow es_index_row(EsIndexed system, bool forNetplay, bool forAchievements, bool isAnyOpen);

	void es_netplay_core(EsText name, void* out, EsAppend append);        // the name of the file of a core of the lobby
	void es_netplay_game_name(EsText name, void* out, EsAppend append);   // without what changes from one computer to another
	// "file": without its extension. "wanted": from es_netplay_game_name
	bool es_netplay_is_game(EsText name, EsText file, EsText wanted);

	// The choices and conditions of the pages of the menus
	void es_power_saver_choices(EsText current, void* context, void (*add)(void* context, EsRowLabel label, EsText value, bool isChosen));
	bool es_power_saver_turns_sounds_off(EsText current, EsText selected);
	EsText es_timezone_selected(EsText current, EsTexts available);
	bool es_ui_mode_needs_confirmation(EsText selected);
	bool es_exit_kid_mode_direct(EsText mode);
	void es_log_level_choices(EsText current, void* context, void (*add)(void* context, EsRowLabel label, EsText value, bool isChosen));
	EsText es_log_level_setting(EsText selected);
	void es_brightness_suffix(size_t number, void* out, EsAppend append);
	void es_brightness_setting(size_t number, void* out, EsAppend append);
	void es_boot_game_label(EsText path, void* out, EsAppend append);
	bool es_game_achievements_entry_shown(bool globalOn, bool menuItem, bool hasUsername);
	bool es_autoconfig_controllers_shown(bool hasGlobalOption, bool anyCompatible);
	bool es_system_configuration_shown(bool isCollection, bool isGameSystem, bool ignorePlatform, bool hasFeatures, bool hasEmulatorSelection);
	bool es_emulator_settings_shown(bool isCollection, size_t emulatorCount, size_t firstCoreCount);
	bool es_decorations_available(bool isRetroArch, bool retroarchSupported, bool isStandaloneBezel, bool bezelEnabled);
	// Whether an entry of a list with AUTO is selected. place: -1 for AUTO, or the index in values
	bool es_auto_choice_selected(EsTexts values, EsText current, int32_t place);
	struct EsConfigEmulatorChoice
	{
		EsText name;
		EsTexts cores;
	};
	struct EsConfigEmulatorChoices
	{
		const EsConfigEmulatorChoice* items;
		size_t count;
	};
	void es_configuration_emulator_choices(EsConfigEmulatorChoices emulators, EsText currentEmulator, EsText currentCore, void* context, void (*add)(void* context, const EsRowLabel* label, EsText value, bool isChosen));
	void es_split_emulator_choice(EsText selected, EsText* emulator, EsText* core);
	// The choices of emulators and cores of a system settings page, with AUTO first
	void es_system_emulator_choices(EsConfigEmulatorChoices emulators, EsText current, void* context, void (*add)(void* context, const EsRowLabel* label, EsText value, bool isChosen));
	void es_system_core_choices(EsConfigEmulatorChoices emulators, EsText emulatorName, EsText current, void* context, void (*add)(void* context, const EsRowLabel* label, EsText value, bool isChosen));
}

#endif   // ES_RUST_CHOICES_H
