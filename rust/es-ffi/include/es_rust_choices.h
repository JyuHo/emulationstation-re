#pragma once
#ifndef ES_RUST_CHOICES_H
#define ES_RUST_CHOICES_H

// Part of es_rust.h: some choices of the menus (es-utils/src/menu_choices.rs), and the games of the NetPlay lobby
// (es-utils/src/netplay_games.rs).

#include "es_rust_text.h"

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
}

#endif   // ES_RUST_CHOICES_H
