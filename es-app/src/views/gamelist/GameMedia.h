#pragma once
#ifndef ES_APP_VIEWS_GAMELIST_GAME_MEDIA_H
#define ES_APP_VIEWS_GAMELIST_GAME_MEDIA_H

#include "es_rust_game_list.h"

class FileData;
class Window;

namespace GameMedia
{
	// Opens a media of this game, if there is one. Nothing without a game
	void show(Window* window, FileData* game, EsGameListAction action);
}   // namespace GameMedia

#endif   // ES_APP_VIEWS_GAMELIST_GAME_MEDIA_H
