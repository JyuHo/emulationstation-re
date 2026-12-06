#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "GuiGameAchievements.h"
#include "LocaleES.h"
#include "guis/GuiImageViewer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

// Media entries only appear when the file exists (or, for achievements, when
// the game has cheevos). Each viewer closes the panel before opening.
void GuiGameOptions::setupMediaSection()
{
	FileData* game = mGame;

	bool hasManual = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::PDFEXTRACTION) && Utils::FileSystem::exists(game->getMetadata(MetaDataId::Manual));
	bool hasMagazine = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::PDFEXTRACTION) && Utils::FileSystem::exists(game->getMetadata(MetaDataId::Magazine));
	bool hasMap = Utils::FileSystem::exists(game->getMetadata(MetaDataId::Map));
	bool hasVideo = Utils::FileSystem::exists(game->getMetadata(MetaDataId::Video));
	bool hasAlternateMedias = game->getSourceFileData()->getFileMedias().size() > 0;
	bool hasCheevos = game->hasCheevos();

	if (!(hasManual || hasMap || hasCheevos || hasMagazine || hasVideo || hasAlternateMedias))
		return;

	mMenu.addGroup(_("GAME MEDIA"));

	// Manuals and magazines use the PDF viewer; maps and videos use the image
	// and video viewers.

	if (hasManual)
	{
		mMenu.addEntry(_("VIEW GAME MANUAL"), false, [this, game]
		    {
			GuiImageViewer::showPdf(mWindow, game->getMetadata(MetaDataId::Manual));
			close(); });
	}

	if (hasMagazine)
	{
		mMenu.addEntry(_("VIEW GAME MAGAZINE"), false, [this, game]
		    {
			GuiImageViewer::showPdf(mWindow, game->getMetadata(MetaDataId::Magazine));
			close(); });
	}

	if (hasMap)
	{
		mMenu.addEntry(_("VIEW GAME MAP"), false, [this, game]
		    {
			auto imagePath = game->getMetadata(MetaDataId::Map);
			GuiImageViewer::showImage(mWindow, imagePath, Utils::String::toLower(Utils::FileSystem::getExtension(imagePath)) != ".pdf");
			close(); });
	}

	if (hasVideo)
	{
		mMenu.addEntry(_("VIEW FULLSCREEN VIDEO"), false, [this, game]
		    {
			auto imagePath = game->getMetadata(MetaDataId::Video);
			GuiVideoViewer::playVideo(mWindow, imagePath);
			close(); });
	}

	if (hasAlternateMedias)
	{
		mMenu.addEntry(_("VIEW GAME MEDIA"), false, [this, game]
		    {
			auto imageList = game->getSourceFileData()->getFileMedias();
			GuiImageViewer::showImages(mWindow, imageList);
			close(); });
	}

	setupAchievementsEntry(hasCheevos);
}
