// What the player can change: the metadata, the keys and the options of the emulator.
#include "guis/GameActions.h"

#include "Gamelist.h"
#include "guis/GuiGameScraper.h"
#include "guis/GuiMenu.h"
#include "scrapers/Scraper.h"
#include "views/ViewController.h"

// Scraping runs in its own screen and reloads the gamelist when done.
void GameActions::scrape(Window* window, FileData* game)
{
	ScraperSearchParams scraperParams;
	scraperParams.game = game;
	scraperParams.system = game->getSourceFileData()->getSystem();

	GuiGameScraper* scr = new GuiGameScraper(window, scraperParams, [game, scraperParams](const ScraperSearchResult& result)
	    {
		game->importP2k(result.p2k);
		game->getMetadata().importScrappedMetadata(result.mdl);
		game->detectLanguageAndRegion(true);
		game->getMetadata().setScrapeDate(result.scraper);

		updateGamelist(scraperParams.system);

		ViewController::get()->onFileChanged(game, FILE_METADATA_CHANGED); });

	window->pushGui(scr);
}

void GameActions::editKeys(Window* window, FileData* game)
{
	GuiMenu::editKeyboardMappings(window, game, true);
}

void GameActions::viewKeys(Window* window, FileData* game)
{
	GuiMenu::editKeyboardMappings(window, game, false);
}

void GameActions::openAdvancedOptions(Window* window, FileData* game)
{
	GuiMenu::popGameConfigurationGui(window, game);
}
