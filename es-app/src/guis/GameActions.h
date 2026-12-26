#pragma once
#ifndef ES_APP_GUIS_GAME_ACTIONS_H
#define ES_APP_GUIS_GAME_ACTIONS_H

class FileData;
class Window;

// What the entries of the menu of a game do. The menu closes just after
namespace GameActions
{
	void openManual(Window* window, FileData* game);
	void openMagazine(Window* window, FileData* game);
	void openMap(Window* window, FileData* game);
	void openVideo(Window* window, FileData* game);
	void openMedias(Window* window, FileData* game);
	void openAchievements(Window* window, FileData* game);
	void openSaveStates(Window* window, FileData* game);
	void launchGame(Window* window, FileData* game);
	void openNetplay(Window* window, FileData* game);
	void findSimilarGames(Window* window, FileData* game);
	void scrape(Window* window, FileData* game);
	void editKeys(Window* window, FileData* game);
	void viewKeys(Window* window, FileData* game);
	void openAdvancedOptions(Window* window, FileData* game);
}   // namespace GameActions

#endif   // ES_APP_GUIS_GAME_ACTIONS_H
