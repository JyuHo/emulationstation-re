#include "scrapers/Scraper.h"

#include "FileData.h"
#include "utils/RustText.h"

std::string ScraperSearchParams::getGameName()
{
	std::string name;
	es_scraper_game_name(Utils::RustText::view(game->getSystemName()), Utils::RustText::view(game->getName()), &name, Utils::RustText::append);
	return name;
}
