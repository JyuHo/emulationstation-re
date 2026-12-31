#pragma once
#ifndef ES_RUST_UI_MORE_H
#define ES_RUST_UI_MORE_H

// Part of es_rust.h: the remaining rules of the pages of the interface (es-utils/src/key_editor.rs, ...).

#include "es_rust_online_versus.h"
#include "es_rust_panel_state.h"
#include "es_rust_settings_page.h"

extern "C"
{
	// The tabs of the page of the keyboard mappings
	void es_key_tabs(bool isEditable, bool player2, bool player3, bool player4, void* out,
	    void (*add)(void* out, EsRowLabel label, EsText id, bool isFirst));

	// The columns of a row of the keyboard mappings
	struct EsKeyEntryLayout
	{
		bool hasCombinations;
		float iconMaxWidth;
		float iconMaxHeight;
		float iconPercent;
		float spacerPercent;
		int32_t titleColumn;
		float titlePercent;
		float targetsPercent;
		float rowHeight;
	};
	EsKeyEntryLayout es_key_entry_layout(float textHeight, bool hasCombinations, float windowWidth);

	// The size and the place of the keyboard mappings page
	struct EsKeyPage
	{
		float width;
		float height;
		float x;
		float y;
		float windowWidth;
	};
	EsKeyPage es_key_page(float screenWidth, float screenHeight, bool fullScreen);
	struct EsKeyPageRows
	{
		float title;
		float subtitle;
		float spacing;
		float first;
		float tabs;
		float buttons;
	};
	EsKeyPageRows es_key_page_rows(float screenHeight, float sizeHeight, float titleHeight, float subtitleHeight, bool hasTabs, float buttonsHeight);

	enum class EsKeyMouseRow : uint8_t
	{
		Hidden,
		Choice,
		Text,
	};
	EsKeyMouseRow es_key_mouse_row(bool isEditable, EsText stick);
	void es_key_mouse_choices(EsText stick, void* out, void (*add)(void* out, EsRowLabel label, EsText value, bool isChosen));
	EsRowLabel es_key_mouse_text(EsText stick);

	enum class EsKeyHelpAction : uint8_t
	{
		Back,
		Save,
		Delete,
		EditDescription,
	};
	void es_key_help_actions(bool hasSelection, void* out, void (*add)(void* out, EsKeyHelpAction action));
	bool es_key_starts_combinations(size_t buttons, bool isEditable, bool hasCombinations);
	void es_key_help_prompts(bool hasSelection, void* out, void (*add)(void* out, EsText button, EsRowLabel label));
	// The rules of the remaining pages of the game and list options
	void es_custom_collection_name(EsText editingSystem, EsText bundleName, bool cursorIsFolder, EsText cursorName, EsText cursorSystem, void* out, EsAppend append);
	struct EsGameCollectionInfo
	{
		EsText name;
		bool isDynamic;
		bool isEnabled;
		bool isIncluded;
	};
	enum class EsGameCollectionEntryKind : uint8_t
	{
		Toggle,
		Picker,
	};
	struct EsGameCollectionEntry
	{
		EsGameCollectionEntryKind kind;
		EsRowLabel label;
		EsRowLabel target;
		EsText collection;
	};
	void es_game_collection_entries(bool isFavorite, const EsGameCollectionInfo* collections, size_t count, void* out, void (*add)(void* out, const EsGameCollectionEntry* entry));
	bool es_collection_dialog_wanted(bool isStatic, bool isEnabled, bool isIncluded);
	typedef void (*EsUiSay)(void* out, EsRowLabel piece);
	bool es_game_achievements_description(bool supported, EsText core, EsText emulator, EsText compatibleCores, void* out, EsUiSay say);
	struct EsGameOptionsPanel
	{
		float width;
		float height;
		float maxHeight;
		float fromX;
		float fromY;
		float toX;
		float toY;
		bool fullScreen;
	};
	EsGameOptionsPanel es_game_options_panel(float screenWidth, float screenHeight, bool fullScreen, float textSWidth, float menuWidth, float menuHeight);
	struct EsGameListViewText
	{
		EsText name;
		EsText displayName;
	};
	struct EsGameListStyle
	{
		EsRowLabel label;
		EsText value;
		bool isChosen;
	};
	bool es_game_list_styles(const EsGameListViewText* views, size_t count, EsText viewMode, void* out, void (*add)(void* out, const EsGameListStyle* style));
	bool es_gamelist_save_sort(bool fromPlaceholder, bool isBundle);
	bool es_gamelist_view_clears_subsets(EsText currentMode, EsText selectedMode);
	void es_gamelist_subset_prefix(EsText themeFolder, void* out, EsAppend append);
	struct EsGamelistCloseEffects
	{
		bool reloadTheme;
		bool reloadCollection;
		bool reloadGameList;
	};
	EsGamelistCloseEffects es_gamelist_close_effects(bool viewModeChanged, bool filtersChanged, bool isCollection, bool isBundle);
	bool es_gamelist_filter_removes_index(bool isFiltered);
	uint32_t es_gamelist_sort_id(uint32_t current, size_t count);
	enum class EsOptionsInput : uint8_t
	{
		None,
		Close,
		Advanced,
	};
	EsOptionsInput es_game_options_input(bool backOrSelect, bool isDown, bool x, bool hasAdvanced);
	bool es_list_options_input(bool backOrSelect, bool isDown);
	bool es_collection_can_delete(EsText name, EsText bundleName);
	bool es_system_information_own_lines(float width, float menuWidth);
	struct EsAchievementPagesPlacement
	{
		float width;
		float height;
		float x;
		float y;
	};
	EsAchievementPagesPlacement es_achievement_pages_center(float screenWidth, float screenHeight, bool fullScreen);

	// The pages of ES-ONLINE
	struct EsOnlineArea
	{
		float x;
		float y;
		float w;
		float h;
	};
	enum class EsOnlineDetailsKind : uint8_t
	{
		None,
		Closed,
		Open,
	};
	struct EsOnlineHomePanel
	{
		EsOnlineArea area;
		EsOnlineArea body;
		float openness;
		uint32_t shade;
		EsOnlineArea picture;
		float margin;
		float room;
		EsOnlineArea name;
		float nameSize;
		bool isOpen;
		EsOnlineDetailsKind detailsKind;
		EsOnlineArea details;
		float detailsSize;
		bool waitingShown;
		EsOnlineArea waitingDot;
		EsOnlineArea waitingText;
	};
	void es_online_home_layout(EsOnlineArea screen, const uint32_t* colors, const float* openness, size_t count, bool hasWaiting, void* out, void (*add)(void* out, size_t index, const EsOnlineHomePanel* panel));
	EsOnlineArea es_online_profile_avatar_area(size_t index);
	EsOnlineArea es_online_profile_avatar_sprite(size_t index);
	EsOnlineArea es_online_profile_avatar_label(size_t index);
	EsOnlineArea es_online_profile_color_area(size_t index);
	struct EsOnlineColorAreas
	{
		EsOnlineArea inner;
		EsOnlineArea frame;
	};
	EsOnlineColorAreas es_online_profile_color_areas(size_t index, bool isChosen);
	EsOnlineArea es_online_key_action_area(size_t index);
	EsOnlineArea es_online_ranking_line_area(size_t index);
	EsOnlineRankingFormat es_online_ranking_place_format(int64_t missing);
	enum class EsOnlineChallengeButton : uint8_t
	{
		MissingGame,
		Play,
		Over,
	};
	EsOnlineChallengeButton es_online_challenge_button(bool hasGame, bool isRunning);
	EsOnlineArea es_online_challenge_row_area(size_t index);
	float es_online_challenge_result_x(size_t index);
	EsOnlineArea es_online_versus_card_area(size_t place);
	EsOnlineArea es_online_versus_action_area(EsOnlineArea details, size_t index, size_t count);
	size_t es_online_versus_filtered_position(const size_t* shown, size_t count, bool hasBefore, size_t beforeAllIndex);
	bool es_online_versus_ranking_available(bool isCoop, size_t gameCount);
	float es_online_opponent_bar_width(int32_t left, int32_t patience);
	bool es_online_services_allowed(bool isKid, bool isKiosk);
	void es_online_main_menu_marker(bool onlineEnabled, bool achievementsMenu, bool achievementsGlobal, EsText username, void* out, EsAppend append);
	enum EsOnlineServices : uint8_t
	{
		ES_ONLINE_SERVICE_ONLINE = 1,
		ES_ONLINE_SERVICE_CHALLENGES = 2,
		ES_ONLINE_SERVICE_ACHIEVEMENTS = 4,
		ES_ONLINE_SERVICE_NETPLAY = 8,
		ES_ONLINE_SERVICE_ROMM = 16,
		ES_ONLINE_SERVICE_SCRAPER = 32,
	};
	uint8_t es_online_services_mask(bool hasAchievementsScript, bool hasNetplayScript, bool netplayActivated);

	// The pages of Versus, the search and the challenges
	bool es_versus_host_needs_network_choice(bool isFlycast);
	bool es_versus_host_waits(bool isFlycast, bool onInternet);
	enum class EsVersusSearchOutcome : uint8_t
	{
		None,
		Play,
		Error,
		Refused,
	};
	EsVersusSearchOutcome es_versus_search_outcome(bool hasMatch, bool hasError, bool isRefused);
	bool es_versus_search_cancels(bool isBack, bool isDown);
	bool es_versus_join_needs_no_match_error(bool hasMatch, bool hasError);
	bool es_versus_join_asks_question(EsText question);
	void es_challenge_show_text(bool timed, int64_t score, void* out, EsAppend append);
	enum class EsChallengeState : uint8_t
	{
		Running,
		Coming,
		Over,
	};
	enum class EsChallengePeriodText : uint8_t
	{
		Coming,
		Over,
		NoEnd,
		LastDay,
		DaysLeft,
	};
	EsChallengePeriodText es_challenge_period_text(EsChallengeState state, int64_t days);
	enum class EsChallengeSessionText : uint8_t
	{
		NotReadable,
		NotSaved,
		Score,
		DoesNotCount,
		NoTime,
		NoScore,
	};
	struct EsChallengeSessionResult
	{
		EsChallengeSessionText kind;
		bool timed;
		int64_t score;
	};
	EsChallengeSessionResult es_challenge_session_text(bool readable, bool saved, size_t valid, size_t runs, bool timed, int64_t best);
	EsText es_challenge_title(EsText name);   // a part of the given text
	void es_challenge_subtitle(EsText news, EsText rules, EsText describe, void* out, EsAppend append);
	EsRowLabel es_challenge_play_description(bool timed);
	void es_challenge_missing_game(EsText systemName, EsText firstGame, void* out, EsAppend append);
	typedef int64_t (*EsChallengeRankingScore)(void* ranking, size_t index);
	void es_challenge_launch_scores(size_t rankingCount, void* ranking, EsChallengeRankingScore scoreAt, bool hasBest, int64_t best, void* out, void (*add)(void* out, int64_t score));
	enum EsChallengeRunSuffix : uint8_t
	{
		ES_CHALLENGE_RUN_FINISHED = 1,
		ES_CHALLENGE_RUN_CONTINUED = 2,
		ES_CHALLENGE_RUN_WRONG_SETTINGS = 4,
		ES_CHALLENGE_RUN_SENT = 8,
	};
	uint8_t es_challenge_run_suffixes(bool finished, EsText refused, bool sent);
	int64_t es_challenge_rank(int64_t previousRank, size_t index, int64_t score, bool hasPrevious, int64_t previousScore, bool isOfficial);
	size_t es_challenge_shown_runs(size_t count);
	size_t es_challenge_shown_scores(size_t count);

	// The controllers, the system information, the achievements, the control center and the hashes
	bool es_controller_player_missing(int32_t place, EsText chosenName);
	bool es_controller_player_default_selected(int32_t place, bool isMissing);
	bool es_controller_player_pad_selected(int32_t place, size_t padIndex);
	enum class EsControllerPadSaveKind : uint8_t
	{
		Unchanged,
		Default,
		Pad,
	};
	struct EsControllerPadSave
	{
		EsControllerPadSaveKind kind;
		size_t pad;
	};
	EsControllerPadSave es_controller_pad_save(bool changed, int32_t selected, size_t padCount);
	void es_controller_pad_label(int32_t deviceIndex, EsText name, void* out, EsAppend append);
	void es_controller_pad_setting_key(int32_t player, EsText field, void* out, EsAppend append);
	EsText es_controller_default_pad_name(void);
	EsRowLabel es_controllers_settings_label(void);
	bool es_controllers_has_gyro(size_t padCount);
	EsMemory es_control_center_gpu_vram(void);   // sysfs, or nvidia-smi kept for five seconds
	int32_t es_control_center_memory_percent(double total, int32_t percent);
	struct EsControlCenterMainRow
	{
		EsRowLabel label;
		float share;
		bool isDim;
	};
	void es_control_center_main_rows(void* out, void (*add)(void* out, const EsControlCenterMainRow* row));
	struct EsControlCenterKeyMap
	{
		bool isEscape;
		bool up;
		bool down;
		bool left;
		bool right;
		bool a;
		bool start;
		bool y;
		bool b;
		bool select;
	};
	EsPanelKey es_control_center_panel_key(const EsControlCenterKeyMap* keys);
	int32_t es_service_list_kept_cursor(int32_t cursor, size_t count);
	void es_hash_open_systems(bool isGameList, bool hasSystem, EsText systemName, bool isGroup, EsTexts children, void* out, void (*add)(void* out, EsText name));
	bool es_game_actions_map_is_image(EsText path);
	bool es_game_actions_netplay_connected(EsText ip);

}

#endif   // ES_RUST_UI_MORE_H
