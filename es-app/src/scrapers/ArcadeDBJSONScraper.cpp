#include "scrapers/ArcadeDBData.h"
#include "scrapers/ArcadeDBJSONScraper.h"
#include "scrapers/ScraperDate.h"

// ArcadeDB scraper: queries arcadeitalia.net for MAME entries and converts the JSON payload into
// scraper results. Only the fields present in the response are filled: title or short title,
// history, year, manufacturer, genre and player count. Media URLs are resolved from the
// configured image, thumbnail, logo, title shot and video sources. A response is accepted only
// when its release number is recent enough, and games that fail to parse are skipped without
// aborting the whole batch. Requests are built from the ROM name, or from the name override when
// the user corrected it.

#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/TimeUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "Genres.h"
#include "es_rust.h"

using Utils::RustText::text;
using Utils::RustText::view;

using namespace PlatformIds;

void ArcadeDBScraper::generateRequests(const ScraperSearchParams& params,
	std::queue<std::unique_ptr<ScraperRequest>>& requests, std::vector<ScraperSearchResult>& results)
{
	const std::string stem = params.nameOverride.empty() ? Utils::FileSystem::getStem(params.game->getPath()) : "";
	std::string path;
	es_arcade_db_search_url(view(params.nameOverride), view(stem), &path, Utils::RustText::append);
	requests.push(std::unique_ptr<ScraperRequest>(new ArcadeDBJSONRequest(results, path, params.isManualScrape)));
}
bool ArcadeDBScraper::isSupportedPlatform(SystemData* system)
{
	if (!system)
		return false;

	return es_arcade_db_supports_platform(true, Utils::RustText::view(system->getName()), system->hasPlatformId(PlatformIds::ARCADE), system->hasPlatformId(PlatformIds::NEOGEO), system->hasPlatformId(PlatformIds::LCD_GAMES));
}

namespace
{
	void addField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ScraperSearchResult*>(out)->mdl.set(static_cast<MetaDataId>(id), text(value));
	}

	void addArcadeDbMedia(void* out, uint8_t id, EsText url, EsText format) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(text(url), text(format));
	}

	void processGame(const ArcadeDB::Game& game, std::vector<ScraperSearchResult>& results)
	{
		auto settings = Settings::getInstance();
		const std::string imageSource = settings->getString("ScrapperImageSrc");
		const std::string thumbSource = settings->getString("ScrapperThumbSrc");
		const std::string logoSource = settings->getString("ScrapperLogoSrc");
		const EsArcadeDbMediaSettings choices = {
			view(imageSource),
			view(thumbSource),
			view(logoSource),
			settings->getBool("ScrapeTitleShot"),
			settings->getBool("ScrapeVideos"),
		};

		EsArcadeDbGame values{};
		values.name = view(game.name);
		values.description = view(game.description);
		values.year = view(game.year);
		values.manufacturer = view(game.manufacturer);
		values.genre = view(game.genre);
		values.players = view(game.players);
		for (size_t i = 0; i < game.medias.size(); ++i)
			values.medias[i] = view(game.medias[i]);

		ScraperSearchResult result("ArcadeDB");
		const EsScraperDateHost dateHost = scraperDateHost();
		es_arcade_db_result(&values, &choices, Genres::names(), &dateHost, &result, addField, addArcadeDbMedia);
		results.push_back(result);
	}
}   // namespace

// Process should return false only when we reached a maximum scrap by minute, to retry
bool ArcadeDBJSONRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	std::string error;
	switch (ArcadeDB::checkGames(response, error))
	{
	case ArcadeDB::Answer::Right:
		break;

	case ArcadeDB::Answer::Unreadable:
		error = "ArcadeDBJSONRequest - Error parsing JSON. \n\t" + error;
		setError(error);
		LOG(LogError) << error;
		return true;

	case ArcadeDB::Answer::WrongRelease:
		LOG(LogWarning) << "ArcadeDBJSONRequest - Response had wrong format.\n";
		return true;

	case ArcadeDB::Answer::NoGames:
		LOG(LogWarning) << "ArcadeDBJSONRequest - Response had no game data.\n";
		return true;
	}

	for (const ArcadeDB::Game& game : ArcadeDB::parseGames(response, Settings::getInstance()->getBool("ScrapeShortTitle")))
		processGame(game, results);

	return true;
}
