#pragma once
#ifndef ES_APP_VIEWS_GAMELIST_GAME_BADGES_H
#define ES_APP_VIEWS_GAMELIST_GAME_BADGES_H

#include "es_rust_game_details.h"

#include <string>
#include <vector>

class FileData;
class ImageComponent;

// A picture of the game that a theme can show, with those to try for it (rust/es-utils/src/game_details.rs)
struct GamePicture
{
	EsGamePicture kind;
	ImageComponent* component = nullptr;   // only when the theme has it

	static std::vector<GamePicture> all();
	std::string find(FileData* game) const;
};

// A picture that tells something about the game: a favorite, a game with a manual, for children...
struct GameBadge
{
	EsGameBadge kind;
	ImageComponent* component = nullptr;   // only when the theme has it

	static std::vector<GameBadge> all();
};

namespace GameBadges
{
	// Shows those that are true for this game
	void update(const std::vector<GameBadge>& badges, FileData* game);
}   // namespace GameBadges

#endif   // ES_APP_VIEWS_GAMELIST_GAME_BADGES_H
