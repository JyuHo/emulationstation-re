#include "scrapers/Scraper.h"

#include "ApiKeys.h"
#include "FileData.h"
#include "ArcadeDBJSONScraper.h"
#include "GamesDBJSONScraper.h"
#include "ScreenScraper.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/RustText.h"
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>
#include <fstream>
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include <thread>
#include <SDL3/SDL_timer.h>
#include "HfsDBScraper.h"
#include "IGDBScraper.h"

#define OVERQUOTA_RETRY_DELAY 15000
#define OVERQUOTA_RETRY_COUNT 5

// Scrapers are registered once, in display order. Services that need an API key
// are only compiled in when CMake generated the corresponding define.
std::string Scraper::getScraperName(Scraper* scraper)
{
	for (const auto& engine : scrapers)
		if (scraper == engine.second)
			return engine.first;

	return std::string();
}

Scraper* Scraper::getScraper(const std::string name)   // NOLINT(performance-unnecessary-value-param): public signature
{
	std::string configured;
	if (name.empty())
		configured = Settings::getInstance()->getString("Scraper");

	std::string scraper;
	es_scraper_resolve_name(Utils::RustText::view(name), Utils::RustText::view(configured), &scraper, Utils::RustText::append);

	for (const auto& scrap : Scraper::scrapers)
		if (scrap.first == scraper)
			return scrap.second;

	return nullptr;
}

// True when the name stored in the settings resolves to a compiled scraper.
bool Scraper::isValidConfiguredScraper()
{
	return getScraper() != nullptr;
}

std::unique_ptr<MDResolveHandle> ScraperSearchResult::resolveMetaDataAssets(const ScraperSearchParams& search)
{
	return std::unique_ptr<MDResolveHandle>(new MDResolveHandle(*this, search));
}

std::unique_ptr<ScraperSearchHandle> Scraper::search(const ScraperSearchParams& params)
{
	std::unique_ptr<ScraperSearchHandle> handle(new ScraperSearchHandle());
	generateRequests(params, handle->mRequestQueue, handle->mResults);
	return handle;
}

std::vector<std::string> Scraper::getScraperList()
{
	std::vector<std::string> list;
	for (const auto& it : Scraper::scrapers)
		list.push_back(it.first);

	return list;
}
