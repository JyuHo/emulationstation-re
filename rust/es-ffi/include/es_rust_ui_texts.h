#pragma once
#ifndef ES_RUST_UI_TEXTS_H
#define ES_RUST_UI_TEXTS_H

// Part of es_rust.h: the remaining rules of texts, plurals and formatting of the interface
// (es-utils/src/ui_texts.rs and the text functions of the pages' modules).
// C++ keeps the components, the objects and gettext.

#include "es_rust_ui_more.h"

extern "C"
{
	// The plurals that gettext chooses with ngettext. The order is the one of ui_texts.rs.
	enum class EsUiPlural : uint8_t
	{
		StartsInDays,      // ngettext("Starts in %i day", "Starts in %i days", count)
		DaysLeft,          // ngettext("%i day left", "%i days left", count)
		PlayersWaiting,    // ngettext("%i player is waiting", "%i players are waiting", count)
		SecondsToAnswer,   // ngettext("%i second to answer", "%i seconds to answer", count)
		Accounts,          // ngettext("%i ACCOUNT OF %i", "%i ACCOUNTS OF %i", count)
		Collections,       // ngettext("%i COLLECTION", "%i COLLECTIONS", count)
		Items,             // ngettext("%i ITEM", "%i ITEMS", count)
		Games,             // ngettext("%i GAME", "%i GAMES", count)
		FolderGames,       // ngettext("This folder contains %i game, including: %s", "... games ...", count)
	};

	// Gives a text of gettext through append: translated when isTranslated is true
	typedef void (*EsUiTranslate)(void* context, EsText text, bool isTranslated, void* out, EsAppend append);
	// Gives the form that ngettext chooses for count, before its placeholders are filled
	typedef void (*EsUiPluralText)(void* context, EsUiPlural plural, int32_t count, void* out, EsAppend append);
	// Gives pgettext("joystick", text)
	typedef void (*EsUiJoystick)(void* context, EsText text, void* out, EsAppend append);
	struct EsUiTexts
	{
		void* context;
		EsUiTranslate translate;
		EsUiPluralText plural;
		EsUiJoystick joystick;
	};

	// Challenge page: period, end of run, description of a run and rank label
	void es_challenge_period_message(EsChallengeState state, int64_t days, const EsUiTexts* texts, void* out, EsAppend append);
	void es_challenge_session_message(bool readable, bool saved, size_t valid, size_t runs, bool timed, int64_t best, const EsUiTexts* texts, void* out, EsAppend append);
	void es_challenge_run_message(EsText time, EsText seconds, bool finished, EsText refused, bool sent, const EsUiTexts* texts, void* out, EsAppend append);
	void es_challenge_rank_label(int64_t rank, EsText player, void* out, EsAppend append);

	// Online pages: waiting players, opponent, results, score and ranking
	void es_online_waiting_message(int32_t count, const EsUiTexts* texts, void* out, EsAppend append);
	void es_online_opponent_ping_message(int32_t ping, EsText connection, void* out, EsAppend append);
	void es_online_opponent_seconds_message(int32_t seconds, const EsUiTexts* texts, void* out, EsAppend append);
	typedef void (*EsUiAddChallengeResult)(void* out, EsText label, EsText value);
	void es_online_challenge_result_rows(bool timed, size_t runsCount, bool firstCounts, int64_t firstScore, EsText rank, const EsUiTexts* texts, void* out, EsUiAddChallengeResult add);
	void es_online_versus_score_message(EsText outcome, uint32_t won, uint32_t lost, uint32_t drawn, const EsUiTexts* texts, void* out, EsAppend append);
	void es_online_ranking_results(uint32_t won, uint32_t lost, const EsUiTexts* texts, void* out, EsAppend append);
	void es_online_ranking_place(uint32_t place, uint32_t missing, const EsUiTexts* texts, void* out, EsAppend append);
	void es_online_ranking_points(int32_t rating, const EsUiTexts* texts, void* out, EsAppend append);

	// Pages that install things and collections of a game
	EsRowLabel es_installer_empty_label(void);
	void es_theme_remove_text(EsText name, EsText error, int32_t code, void* context, EsUiSay say);
	void es_installer_queue_message(EsText name, const EsUiTexts* texts, void* out, EsAppend append);
	void es_game_collection_entry_message(EsText label, bool labelIsTranslated, EsText target, bool targetIsTranslated, const EsUiTexts* texts, void* out, EsAppend append);

	// Keyboard mappings and controllers
	struct EsUiKeyButton
	{
		EsText name;
		EsText label;
		EsText picture;
	};
	typedef void (*EsUiButtonText)(void* context, EsText name, void* out, EsAppend append);
	struct EsUiKeySignsHost
	{
		void* context;
		EsUiButtonText displayName;
		EsUiButtonText picture;
		EsUiJoystick joystick;
	};
	typedef void (*EsUiAddPicture)(void* out, EsText picture);
	void es_key_mapping_signs(const EsUiKeyButton* buttons, size_t count, const EsUiKeySignsHost* host, void* labelOut, EsAppend appendLabel, void* picturesOut, EsUiAddPicture addPicture);
	void es_controller_player_title(int32_t player, const EsUiTexts* texts, void* out, EsAppend append);
	void es_controller_missing_label(EsText chosen, const EsUiTexts* texts, void* out, EsAppend append);

	// Scraper accounts and views
	void es_scraper_accounts_state(const uint8_t* configured, size_t count, const EsUiTexts* texts, void* out, EsAppend append);
	// kind is an EsSystemsInfoKind
	void es_systems_information_text(uint8_t kind, int32_t count, const EsUiTexts* texts, void* out, EsAppend append);
	void es_folder_description(EsTexts names, const EsUiTexts* texts, void* out, EsAppend append);
}

#endif   // ES_RUST_UI_TEXTS_H
