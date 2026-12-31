// The medias of the selected game that a theme can open: its video, its manual, its map, all its pictures, and its
// achievements.

#include "views/gamelist/GameMedia.h"

#include "FileData.h"
#include "guis/GuiGameAchievements.h"
#include "guis/GuiImageViewer.h"
#include "guis/GuiVideoViewer.h"
#include "utils/RustText.h"
#include "es_rust_ui_views.h"

namespace
{
	void showFile(Window* window, EsGameListMediaTarget target, const std::string& path)
	{
		if (path.empty())
			return;

		if (target == EsGameListMediaTarget::Video)
			GuiVideoViewer::playVideo(window, path);
		else if (target == EsGameListMediaTarget::Manual)
			GuiImageViewer::showPdf(window, path);
		else
			GuiImageViewer::showImage(window, path, !es_game_list_is_pdf(Utils::RustText::view(path)));
	}
}   // namespace

void GameMedia::show(Window* window, FileData* game, EsGameListAction action)
{
	if (game == nullptr)
		return;

	const EsGameListMediaTarget target = es_game_list_media_target(action);
	if (target == EsGameListMediaTarget::AllMedias)
	{
		auto images = game->getSourceFileData()->getFileMedias();
		if (!images.empty())
			GuiImageViewer::showImages(window, images);
	}
	else if (target == EsGameListMediaTarget::Achievements)
	{
		const int id = es_game_list_cheevo_id(Utils::RustText::view(game->getMetadata(MetaDataId::CheevosId)));
		if (id != 0)
			GuiGameAchievements::show(window, id);
	}
	else if (target != EsGameListMediaTarget::None)
	{
		const MetaDataId media = target == EsGameListMediaTarget::Video ? MetaDataId::Video
		    : target == EsGameListMediaTarget::Manual                   ? MetaDataId::Manual
		                                                                : MetaDataId::Map;
		showFile(window, target, game->getMetadata(media));
	}
}
