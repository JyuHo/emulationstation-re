#include "scrapers/Scraper.h"

#include "Settings.h"
#include "utils/RustText.h"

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

std::vector<std::string> Scraper::getScraperList()
{
	std::vector<std::string> list;
	for (const auto& it : Scraper::scrapers)
		list.push_back(it.first);

	return list;
}
