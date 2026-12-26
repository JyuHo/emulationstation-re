#pragma once
#ifndef ES_APP_VIEWS_GAMELIST_GAME_FACTS_H
#define ES_APP_VIEWS_GAMELIST_GAME_FACTS_H

#include "es_rust_game_details.h"

class FileData;

namespace GameFacts
{
	// What a badge tells about this game
	EsGameAnswer ask(FileData* game, EsGameFact fact);
}   // namespace GameFacts

#endif   // ES_APP_VIEWS_GAMELIST_GAME_FACTS_H
