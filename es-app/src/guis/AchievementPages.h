#pragma once
#ifndef ES_APP_GUIS_ACHIEVEMENT_PAGES_H
#define ES_APP_GUIS_ACHIEVEMENT_PAGES_H

#include <string>
#include <unordered_map>

class FileData;
class MenuComponent;
class Window;

// What the page of a player and the one of a game do the same way
namespace AchievementPages
{
	// By their numbers at RetroAchievements
	std::unordered_map<std::string, FileData*> findGames();
	FileData* findGame(const std::string& cheevosGameId);
	void launch(Window* window, FileData* game);
	void center(MenuComponent& menu);
}   // namespace AchievementPages

#endif   // ES_APP_GUIS_ACHIEVEMENT_PAGES_H
