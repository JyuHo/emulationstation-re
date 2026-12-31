#pragma once
#ifndef ES_RUST_UI_FINISH_H
#define ES_RUST_UI_FINISH_H

// The last rules of the pages and views of the interface, moved from C++ to Rust (es-utils/src/ui_finish.rs): the
// grouped systems, the audio choices, the facts of the menus, the subsets of the themes, the installed options, the
// settings rows, the badges and details of the lists, the reloads and preloads of the views, the actions of NetPlay and
// RomM, and the keyboard on the screen.

#include "es_rust_game_details.h"
#include "es_rust_keyboard.h"
#include "es_rust_settings_page.h"

extern "C"
{
	// The systems of a group chart: groups can be cleared, listed systems can leave or rejoin their group.
	bool es_collection_grouped_saves(EsTexts groups, EsTexts listed, EsTexts chosen, void* context,
	    bool (*isUngrouped)(void* context, EsText name), void (*write)(void* context, EsText name, bool value));

	// Grouped systems: the check state of a system in its group
	bool es_grouped_system_checked(bool groupUngrouped, bool systemUngrouped);

	// Audio output device and profile: each "device<tab>name" line, with the chosen one added alone if absent.
	void es_sound_choices(EsText selected, EsTexts available, void* context, void (*add)(void* context, EsText name, EsText id, bool isChosen));
	struct EsFavoritesMusic
	{
		bool shouldUse;
		bool resetSetting;
	};
	EsFavoritesMusic es_favorites_music(bool settingOn, bool hasFavorites);
	bool es_favorites_music_saved(bool switchOn, bool hasFavorites);

	// Facts of the main and quit menus
	uint32_t es_quit_facts(bool isQuick, bool songPlaying, bool songHasName, bool pdfScript, bool manualExists, bool canExit, bool canSuspend);
	bool es_main_kodi(bool enabled, bool scriptSupported);
	bool es_main_achievements(bool scriptSupported, bool enabled, bool menuItem, EsText username);
	bool es_main_emulator_choice(bool isCollection, size_t emulatorCount, size_t firstCoreCount);
	uint32_t es_main_facts(bool kodi, bool achievements, bool online, bool full, bool gameSettings, bool emulators, bool themes, bool canUnlock);

	// Theme subset rows: labels, choices, default values and groups
	bool es_theme_subset_label(EsText subset, EsText displayName, void* out, EsAppend append);   // returns whether the label must be translated
	int32_t es_theme_subset_choice_index(bool isSystem, EsText perSystemSetting, EsText commonSetting, EsTexts names);
	bool es_theme_subset_default_name(bool isSystem, EsText commonSetting, EsText themeDefault, EsText itemName, EsText itemDisplayName, void* out, EsAppend append);
	void es_theme_subset_prefix(EsTexts displayNames, void* out, EsAppend append);
	enum class EsThemeSubsetGroup : uint8_t
	{
		None,
		GamelistThemeOptions,
		ThemeOptions,
	};
	EsThemeSubsetGroup es_theme_subset_group(bool hasDisplayName, bool hasAppliesTo, bool* hasThemeGroup, bool* hasAppliesGroup);
	enum class EsThemeSubsetRowKind : uint8_t
	{
		Label,
		Description,
		Spacer,
	};
	EsThemeSubsetRowKind es_theme_subset_row_kind(EsText displayName, EsText prefix, EsText defaultName, size_t itemCount);

	// Extensions and installed option lists
	void es_extension_name(EsText extension, void* out, EsAppend append);
	bool es_extension_hidden(EsText hiddenSetting, EsText name);
	// Returns whether the first choice must be selected because none of them is. The label is in capitals, and translated here
	bool es_installed_choices(EsText current, EsTexts names, void* context, void (*add)(void* context, EsRowLabel label, EsText value, bool isChosen));

	// Choices of a custom feature
	enum class EsFeatureChoiceKind : uint8_t
	{
		Default,
		Shaders,
		VideoFilters,
		Decorations,
		VideoModes,
		Runners,
	};
	struct EsFeatureChoiceItem
	{
		EsText label;
		EsText value;
	};
	// Adds the choices to the list. Returns whether the first choice must be selected. The label of the items is given as is
	bool es_feature_choices(EsFeatureChoiceKind kind, EsText stored, EsText inherited, const EsFeatureChoiceItem* items, size_t count, bool initial, void* context,
	    void (*add)(void* context, EsRowLabel label, EsText value, bool isChosen));

	// Settings rows
	enum class EsUnknownChoiceAction : uint8_t
	{
		Keep,
		AddValue,
		SelectFirst,
	};
	EsUnknownChoiceAction es_settings_unknown_action(bool hasSelection, uint8_t unknown, EsText value);
	bool es_text_switch_write(bool wasOn, bool isOn, EsText on, EsText off, EsText* out);   // the value to write, when the switch moved
	void es_settings_row_variables(uint8_t marks, void* out, void (*add)(void* out, EsText name));

	// Badges of the game lists: the same layout as GameBadge in views/gamelist/GameBadges.h. The facts are asked once
	// each, and only the badges that have a component are shown
	struct EsGameBadgeData
	{
		EsText name;
		EsGameFact fact;
		bool when;
		void* component;
	};
	void es_game_badges_update(const EsGameBadgeData* badges, size_t count, void* askContext, EsGameAnswer (*ask)(void* context, EsGameFact fact), const void* showContext,
	    void (*show)(const void* context, size_t index, bool visible));

	// Details of the game lists: the inline follow/clearing rule
	struct EsDetailsFollow
	{
		bool isClearing;
		int32_t moveBy;
		bool showsSelected;
	};
	EsDetailsFollow es_details_follow(size_t listSize, int32_t cursorIndex, int32_t lastCursor, int32_t scrollingVelocity, bool isScrolling);

	// Reloads and preloads of the views
	struct EsPreloadSystem
	{
		bool isGroupChild;
		bool visible;
	};
	void es_view_preload_plan(const EsPreloadSystem* systems, size_t count, bool splash, void* context, void (*add)(void* context, size_t index, bool load, bool hasProgress, float progress));
	bool es_view_reload_theme_progress(int32_t processed, int32_t count, float* progress);
	enum class EsReloadRestore : uint8_t
	{
		GameList,
		SystemSelect,
		First,
	};
	EsReloadRestore es_view_reload_restore(bool gameList, bool systemSelect, bool hasSystem);
	bool es_view_reload_cursor_restored(bool preloadUI, bool gameList, bool sameSystem);
	struct EsReloadGameSettings
	{
		bool parseGamelistOnly;
		bool ignoreGamelist;
		bool removeMultiDiskContent;
		bool packGamelists;
		bool buildMultiDiskContentCache;
	};
	bool es_view_reload_games_before(bool update, bool parseGamelistOnly, EsReloadGameSettings* out);
	bool es_view_reload_games_after(bool update, bool parseGamelistOnly, bool ignoreGamelist, bool removeMultiDiskContent, EsReloadGameSettings* out);

	// Network and RomM actions
	EsText es_netplay_lobby_url(EsText setting);   // a part of the setting, or the default lobby
	uint16_t es_netplay_lan_port(EsText setting);
	struct EsLanGame
	{
		bool isLan;
		int32_t port;
		EsText ip;
		EsText user;
		EsText crc;
	};
	bool es_netplay_same_lan_game(const EsLanGame* a, const EsLanGame* b);
	enum class EsNetplayRequestStep : uint8_t
	{
		Wait,
		Finish,
		StartRead,
		Fail,
	};
	EsNetplayRequestStep es_netplay_request_step(bool reading, bool isRead, bool statusProgress, bool statusSuccess);
	bool es_netplay_lan_read_due(int32_t timeMs, bool reading);
	enum class EsRommSaveAction : uint8_t
	{
		Resume,
		AskConflict,
		Error,
	};
	EsRommSaveAction es_romm_save_action(uint8_t check);   // Romm::SaveCheck
	bool es_romm_bios_should_check(bool hasGame, bool shouldCheck);
	bool es_romm_saves_should_check(bool hasGame, bool isEnabled);
	enum class EsRommPairingPlan : uint8_t
	{
		Unreachable,
		Code,
		Pairing,
	};
	EsRommPairingPlan es_romm_pairing_plan(bool reachable, bool supportsDevicePairing);

	// Keyboard on the screen: selection of the key layout
	EsKeyPlace es_keyboard_initial_place(EsTexts activeKeys);
	void es_keyboard_accepted(EsTexts selected, EsText current, void* out, void (*add)(void* out, EsText key));
	void es_keyboard_toggled(EsTexts selected, EsText current, void* out, void (*add)(void* out, EsText key));

	// Which editor a text row opens
	enum class EsTextEditorKind : uint8_t
	{
		Custom,
		FileBrowser,
		OnScreenKeyboard,
		TextPopup,
	};
	EsTextEditorKind es_text_editor_kind(bool hasCustom, bool isFolder, bool useOsk);
}

#endif   // ES_RUST_UI_FINISH_H
