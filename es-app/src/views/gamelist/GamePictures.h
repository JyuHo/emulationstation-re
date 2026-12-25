#pragma once
#ifndef ES_APP_VIEWS_GAMELIST_GAME_PICTURES_H
#define ES_APP_VIEWS_GAMELIST_GAME_PICTURES_H

#include "components/ImageGridComponent.h"

#include <string>

class FileData;

// The pictures of a game that the lists show (game_views.rs), or an empty text if it has none.
namespace GamePictures
{
	std::string ofTile(FileData* file, ImageSource source);
	std::string beforeVideo(FileData* file, ImageSource source);
}   // namespace GamePictures

#endif   // ES_APP_VIEWS_GAMELIST_GAME_PICTURES_H
