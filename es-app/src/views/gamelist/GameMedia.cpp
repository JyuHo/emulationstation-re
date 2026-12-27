// The medias of the selected game that a theme can open: its video, its manual, its map, all its pictures, and its
// achievements.

#include "views/gamelist/GameMedia.h"

#include "FileData.h"
#include "guis/GuiGameAchievements.h"
#include "guis/GuiImageViewer.h"
#include "guis/GuiVideoViewer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

namespace
{
	bool isPdf(const std::string& path)
	{
		return Utils::String::toLower(Utils::FileSystem::getExtension(path)) == ".pdf";
	}

	void showFile(Window* window, EsGameListAction action, const std::string& path)
	{
		if (path.empty())
			return;

		if (action == EsGameListAction::Video)
			GuiVideoViewer::playVideo(window, path);
		else if (action == EsGameListAction::Manual)
			GuiImageViewer::showPdf(window, path);
		else
			GuiImageViewer::showImage(window, path, !isPdf(path));
	}
}   // namespace

void GameMedia::show(Window* window, FileData* game, EsGameListAction action)
{
	using enum EsGameListAction;
	if (game == nullptr)
		return;

	if (action == Medias)
	{
		auto images = game->getSourceFileData()->getFileMedias();
		if (!images.empty())
			GuiImageViewer::showImages(window, images);
	}
	else if (action == Achievements)
	{
		const int id = Utils::String::toInteger(game->getMetadata(MetaDataId::CheevosId));
		if (id != 0)
			GuiGameAchievements::show(window, id);
	}
	else
	{
		const MetaDataId media = action == Video ? MetaDataId::Video : (action == Manual ? MetaDataId::Manual : MetaDataId::Map);
		showFile(window, action, game->getMetadata(media));
	}
}
