#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "Gamelist.h"
#include "LocaleES.h"
#include "views/UIModeController.h"
#include "guis/GuiGameScraper.h"
#include "guis/GuiMenu.h"
#include "scrapers/Scraper.h"
#include "views/ViewController.h"

// Options are only offered outside placeholders and custom collection folders.
// The scrape, padtokey, advanced and metadata entries keep that order.
void GuiGameOptions::setupOptionsSection(bool isImageViewer, bool isCustomCollection)
{
	FileData* game = mGame;

	bool fromPlaceholder = game->isPlaceHolder();
	if (isImageViewer)
		fromPlaceholder = true;
	else if (game->getType() == FOLDER && ((FolderData*)game)->isVirtualStorage())
		fromPlaceholder = true;
	else if (game->getType() == FOLDER && mSystem->isCollection())
		fromPlaceholder = true;

	if (!fromPlaceholder && !isCustomCollection && UIModeController::getInstance()->isUIModeFull())
	{
		mMenu.addGroup(_("OPTIONS"));

		// Scraping runs in its own screen and reloads the gamelist when done.
		mMenu.addEntry(_("SCRAPE"), false, [this, game]
		    {
			ScraperSearchParams scraperParams;
			scraperParams.game = game;
			scraperParams.system = game->getSourceFileData()->getSystem();

			GuiGameScraper* scr = new GuiGameScraper(mWindow, scraperParams, [game, scraperParams](const ScraperSearchResult& result)
			{
				game->importP2k(result.p2k);
				game->getMetadata().importScrappedMetadata(result.mdl);
				game->detectLanguageAndRegion(true);
				game->getMetadata().setScrapeDate(result.scraper);

				updateGamelist(scraperParams.system);

				ViewController::get()->onFileChanged(game, FILE_METADATA_CHANGED);
			});

			mWindow->pushGui(scr);

			close(); });

		// Pad-to-key profiles are only editable for games, not folders.
		if (game->getType() != FOLDER)
		{
			if (game->hasKeyboardMapping())
			{
				mMenu.addEntry(_("EDIT PADTOKEY PROFILE"), false, [this, game]
				    {
					GuiMenu::editKeyboardMappings(mWindow, game, true);
					close(); });
			}
			else if (game->isFeatureSupported(EmulatorFeatures::Features::padTokeyboard))
			{
				mMenu.addEntry(_("CREATE PADTOKEY PROFILE"), false, [this, game]
				    {
					GuiMenu::editKeyboardMappings(mWindow, game, true);
					close(); });
			}
		}

		setupAdvancedOptions();
	}
	else if (game->hasKeyboardMapping())
	{
		mMenu.addEntry(_("VIEW PAD TO KEYBOARD INFORMATION"), false, [this, game]
		    {
			GuiMenu::editKeyboardMappings(mWindow, game, false);
			close(); });
	}
}
