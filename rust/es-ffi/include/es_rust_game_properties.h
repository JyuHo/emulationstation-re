#pragma once
#ifndef ES_RUST_GAME_PROPERTIES_H
#define ES_RUST_GAME_PROPERTIES_H

// What the themes can show of a game (es-utils/src/game_properties.rs).

#include "es_rust_text.h"

extern "C"
{
	size_t es_game_extra_place(EsText name);   // where the region, the version... start in the name, or its length
	uint8_t es_game_stars(EsText rating);   // 0 to 5
	int32_t es_game_players(EsText players, void* out, EsAppend append);   // 1 to 9, or 0 with the part of "1-4" or "2+" to show
}

#endif   // ES_RUST_GAME_PROPERTIES_H
