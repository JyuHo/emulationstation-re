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

	void es_netplay_core(EsText name, void* out, EsAppend append);        // the name of the file of a core of the lobby
	void es_netplay_game_name(EsText name, void* out, EsAppend append);   // without what changes from one computer to another
	// "file": without its extension. "wanted": from es_netplay_game_name
	bool es_netplay_is_game(EsText name, EsText file, EsText wanted);
}

#endif   // ES_RUST_CHOICES_H
