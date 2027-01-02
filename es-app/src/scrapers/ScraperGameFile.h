#pragma once
#ifndef ES_APP_SCRAPERS_SCRAPER_GAME_FILE_H
#define ES_APP_SCRAPERS_SCRAPER_GAME_FILE_H

#include "es_rust_scraper_sites.h"

class FileData;

namespace ScraperGameFile
{
	// What the sites need to know of the file of a game, while a search starts
	EsSiteFile of(FileData* game);
}   // namespace ScraperGameFile

#endif   // ES_APP_SCRAPERS_SCRAPER_GAME_FILE_H
