// Theme actions of the simple game list view: an action name from a theme element (back, options,
// launch, search, video, manual, map, medias, cheevos...) is mapped to the matching menu action.
#include "views/gamelist/ISimpleGameListView.h"

#include "FileData.h"
#include "LocaleES.h"
#include "guis/GuiGameAchievements.h"
#include "guis/GuiImageViewer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <string>

bool ISimpleGameListView::onAction(const std::string& action)
{
	if (action == "back")
	{
		goBack();
		return true;
	}

	if (action == "options")
	{
		showGamelistOptions();
		return true;
	}

	if (action == "gameoptions")
	{
		showSelectedGameOptions();
		return true;
	}

	if (action == "launch")
	{
		launchSelectedGame();
		return true;
	}

	if (action == "search")
	{
		showQuickSearch();
		return true;
	}

	if (action == "savestates")
	{
		showSelectedGameSaveSnapshots();
		return true;
	}

	if (action == "favorite")
	{
		toggleFavoritesFilter();
		return true;
	}

	if (action == "random")
	{
		moveToRandomGame();
		return true;
	}

	if (action == "video")
	{
		FileData* game = getCursor();
		if (game != nullptr)
		{
			auto path = game->getMetadata(MetaDataId::Video);
			if (!path.empty())
				GuiVideoViewer::playVideo(mWindow, path);
		}
		return true;
	}

	if (action == "manual")
	{
		FileData* game = getCursor();
		if (game != nullptr)
		{
			auto path = game->getMetadata(MetaDataId::Manual);
			if (!path.empty())
				GuiImageViewer::showPdf(mWindow, path);
		}
		return true;
	}

	if (action == "map")
	{
		FileData* game = getCursor();
		if (game != nullptr)
		{
			auto path = game->getMetadata(MetaDataId::Map);
			if (!path.empty())
				GuiImageViewer::showImage(mWindow, path, Utils::String::toLower(Utils::FileSystem::getExtension(path)) != ".pdf");
		}
		return true;
	}

	if (action == "medias")
	{
		FileData* game = getCursor();
		if (game != nullptr)
		{
			auto imageList = game->getSourceFileData()->getFileMedias();
			if (imageList.size())
				GuiImageViewer::showImages(mWindow, imageList);
		}

		return true;
	}

	if (action == "cheevos")
	{
		FileData* game = getCursor();
		if (game != nullptr)
		{
			auto path = Utils::String::toInteger(game->getMetadata(MetaDataId::CheevosId));
			if (path != 0)
				GuiGameAchievements::show(mWindow, path);
		}

		return true;
	}

	return false;
}
