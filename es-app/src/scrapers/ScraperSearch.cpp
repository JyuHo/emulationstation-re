// The searches of the games: Rust asks the sites, and this file gives it the game
#include "scrapers/Scraper.h"

#include "FileData.h"
#include "SystemData.h"
#include "es_rust_scraper_sites.h"
#include "scrapers/ScraperGameFile.h"
#include "scrapers/ScraperHost.h"
#include "utils/RustText.h"

#include <stdexcept>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	std::vector<uint32_t> platforms(const SystemData* system)
	{
		const auto& ids = system->getPlatformIds();
		return { ids.cbegin(), ids.cend() };
	}
}   // namespace

bool Scraper::isSupportedPlatform(SystemData* system)
{
	const std::vector<uint32_t> ids = platforms(system);
	const std::string name = system->getName();
	return es_site_supports(mKind, view(name), { ids.data(), ids.size() });
}

int Scraper::getThreadCount(std::string& result)
{
	return es_site_threads(ScraperHost::get(), mKind, &result, append);
}

std::unique_ptr<ScraperSearchHandle> Scraper::search(const ScraperSearchParams& params)
{
	FileData* game = params.game;
	const std::vector<uint32_t> ids = platforms(params.system);
	const std::string path = game->getPath();
	const std::string displayName = game->getDisplayName();
	const std::string name = game->getName();
	const std::string storedName = game->getMetadata(MetaDataId::Name);
	const std::string knownMd5 = game->getMetadata(MetaDataId::Md5);
	const std::string crc = game->getMetadata(MetaDataId::Crc32);
	const EsSiteQuery query = {
		params.isManualScrape,
		view(params.nameOverride),
		view(path),
		view(displayName),
		view(name),
		view(storedName),
		view(knownMd5),
		view(crc),
		{ ids.data(), ids.size() },
		ScraperGameFile::of(game),
	};

	std::string error;
	EsSiteSearch* search = es_site_search_start(ScraperHost::get(), mKind, &query, &error, append);
	if (search == nullptr)
		throw std::runtime_error(error);

	return std::make_unique<ScraperSearchHandle>(search, game);
}
