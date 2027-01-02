// The searches of the games: Rust asks the sites, and this file gives it the game
#include "scrapers/Scraper.h"

#include "FileData.h"
#include "SystemData.h"
#include "scrapers/ScraperHost.h"
#include "scrapers/ScraperQuery.h"
#include "utils/RustText.h"

#include <stdexcept>

using Utils::RustText::append;
using Utils::RustText::view;

bool Scraper::isSupportedPlatform(SystemData* system)
{
	const auto& platforms = system->getPlatformIds();
	const std::vector<uint32_t> ids(platforms.cbegin(), platforms.cend());
	const std::string name = system->getName();
	return es_site_supports(mKind, view(name), { ids.data(), ids.size() });
}

int Scraper::getThreadCount(std::string& result)
{
	return es_site_threads(ScraperHost::get(), mKind, &result, append);
}

std::unique_ptr<ScraperSearchHandle> Scraper::search(const ScraperSearchParams& params)
{
	const ScraperQuery query(params);
	std::string error;
	EsSiteSearch* search = es_site_search_start(ScraperHost::get(), mKind, query.get(), &error, append);
	if (search == nullptr)
		throw std::runtime_error(error);

	return std::make_unique<ScraperSearchHandle>(search, params.game);
}
