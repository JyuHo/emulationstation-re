// The media of the game. Each viewer opens over the menu, that closes then.
#include "guis/GameActions.h"

#include "FileData.h"

#include "guis/GuiGameAchievements.h"
#include "guis/GuiImageViewer.h"
#include "es_rust_ui_more.h"
#include "guis/GuiVideoViewer.h"
#include "utils/RustText.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

void GameActions::openManual(Window* window, FileData* game)
{
	GuiImageViewer::showPdf(window, game->getMetadata(MetaDataId::Manual));
}

void GameActions::openMagazine(Window* window, FileData* game)
{
	GuiImageViewer::showPdf(window, game->getMetadata(MetaDataId::Magazine));
}

void GameActions::openMap(Window* window, FileData* game)
{
	auto imagePath = game->getMetadata(MetaDataId::Map);
	GuiImageViewer::showImage(window, imagePath, es_game_actions_map_is_image(Utils::RustText::view(imagePath)));
}

void GameActions::openVideo(Window* window, FileData* game)
{
	auto imagePath = game->getMetadata(MetaDataId::Video);
	GuiVideoViewer::playVideo(window, imagePath);
}

void GameActions::openMedias(Window* window, FileData* game)
{
	auto imageList = game->getSourceFileData()->getFileMedias();
	GuiImageViewer::showImages(window, imageList);
}

void GameActions::openAchievements(Window* window, FileData* game)
{
	GuiGameAchievements::show(window, Utils::String::toInteger(game->getMetadata(MetaDataId::CheevosId)));
}
