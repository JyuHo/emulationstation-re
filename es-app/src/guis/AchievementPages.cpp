#include "guis/AchievementPages.h"

#include "FileData.h"
#include "SystemData.h"
#include "Window.h"
#include "components/MenuComponent.h"
#include "es_rust_ui_more.h"
#include "views/ViewController.h"

// The first game of each number
std::unordered_map<std::string, FileData*> AchievementPages::findGames()
{
	std::unordered_map<std::string, FileData*> games;
	for (auto sys : SystemData::sSystemVector)
	{
		if (!sys->isCheevosSupported())
			continue;

		for (auto file : sys->getRootFolder()->getFilesRecursive(GAME))
		{
			const std::string id = file->getMetadata(MetaDataId::CheevosId);
			if (!id.empty())
				games.emplace(id, file);
		}
	}
	return games;
}

FileData* AchievementPages::findGame(const std::string& cheevosGameId)
{
	const auto games = findGames();
	const auto game = games.find(cheevosGameId);
	return game == games.cend() ? nullptr : game->second;
}

// Closes all the windows: what asks for it is often in one of them, so nothing of it is used here
void AchievementPages::launch(Window* window, FileData* game)
{
	while (window->peekGui() && window->peekGui() != ViewController::get())
		delete window->peekGui();

	ViewController::get()->launch(game);
}

void AchievementPages::center(MenuComponent& menu)
{
	const EsAchievementPagesPlacement place =
	    es_achievement_pages_center(Renderer::getScreenWidth(), Renderer::getScreenHeight(), Renderer::ScreenSettings::fullScreenMenus());
	menu.setSize(place.width, place.height);
	menu.setPosition(place.x, place.y);
}
