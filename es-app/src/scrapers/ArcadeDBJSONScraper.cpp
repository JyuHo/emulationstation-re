#include "scrapers/ArcadeDBData.h"
#include "scrapers/ArcadeDBJSONScraper.h"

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
#include "utils/StringUtil.h"
#include "Genres.h"

using namespace PlatformIds;

void ArcadeDBScraper::generateRequests(const ScraperSearchParams& params,
	std::queue<std::unique_ptr<ScraperRequest>>& requests, std::vector<ScraperSearchResult>& results)
{
	std::string path = "https://adb.arcadeitalia.net";

	std::string cleanName = params.nameOverride;
	if (!cleanName.empty())
	{
		cleanName = Utils::String::replace(cleanName, " ", "");
		cleanName = Utils::String::replace(cleanName, ".", "");

		path += "/service_scraper.php?ajax=query_mame&lang=en&use_parent=1&game_name=" + HttpReq::urlEncode(cleanName);
	}
	else
	{
		cleanName = Utils::String::removeParenthesis(Utils::FileSystem::getStem(params.game->getPath()));
		cleanName = Utils::String::replace(cleanName, " ", "");
		cleanName = Utils::String::replace(cleanName, ".", "");

		path += "/service_scraper.php?ajax=query_mame&lang=en&use_parent=1&game_name=" + HttpReq::urlEncode(cleanName);
	}

	requests.push(std::unique_ptr<ScraperRequest>(new ArcadeDBJSONRequest(results, path, params.isManualScrape)));
}

bool ArcadeDBScraper::isSupportedPlatform(SystemData* system)
{
	if (system && system->getName() == "teknoparrot")
		return false;

	return system && (system->hasPlatformId(PlatformIds::ARCADE) || system->hasPlatformId(PlatformIds::NEOGEO) || system->hasPlatformId(PlatformIds::LCD_GAMES));
}

const std::set<Scraper::ScraperMediaSource>& ArcadeDBScraper::getSupportedMedias()
{
	static std::set<ScraperMediaSource> mdds = {
		ScraperMediaSource::Screenshot,
		ScraperMediaSource::Box2d,
		ScraperMediaSource::Marquee,
		ScraperMediaSource::TitleShot,
		ScraperMediaSource::Video,
		ScraperMediaSource::ShortTitle
	};

	return mdds;
}

namespace
{
	void processGame(const ArcadeDB::Game& game, std::vector<ScraperSearchResult>& results)
	{
		ScraperSearchResult result("ArcadeDB");
		result.mdl.set(MetaDataId::Name, game.name);
		result.mdl.set(MetaDataId::Desc, game.description);
		if (!game.year.empty())
			result.mdl.set(MetaDataId::ReleaseDate, Utils::Time::DateTime(Utils::Time::stringToTime(game.year, "%Y")));

		result.mdl.set(MetaDataId::Developer, game.manufacturer);
		result.mdl.set(MetaDataId::Publisher, game.manufacturer);
		if (!game.genre.empty())
		{
			result.mdl.set(MetaDataId::Genre, game.genre);
			Genres::convertGenreToGenreIds(&result.mdl);
		}

		result.mdl.set(MetaDataId::Players, game.players);
		result.mdl.set(MetaDataId::Rating, "-1");

		// Process medias
		auto art = ArcadeDB::findMedia(game, Settings::getInstance()->getString("ScrapperImageSrc"));
		if (!art.empty())
			result.urls[MetaDataId::Image] = ScraperSearchItem(art, ".png");

		if (!Settings::getInstance()->getString("ScrapperThumbSrc").empty() && Settings::getInstance()->getString("ScrapperThumbSrc") != Settings::getInstance()->getString("ScrapperImageSrc"))
		{
			auto art = ArcadeDB::findMedia(game, Settings::getInstance()->getString("ScrapperThumbSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Thumbnail] = ScraperSearchItem(art, ".png");
		}

		if (!Settings::getInstance()->getString("ScrapperLogoSrc").empty())
		{
			auto art = ArcadeDB::findMedia(game, Settings::getInstance()->getString("ScrapperLogoSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Marquee] = ScraperSearchItem(art, ".png");
		}

		if (Settings::getInstance()->getBool("ScrapeTitleShot"))
		{
			auto art = ArcadeDB::findMedia(game, "sstitle");
			if (!art.empty())
				result.urls[MetaDataId::TitleShot] = ScraperSearchItem(art, ".png");
		}

		if (Settings::getInstance()->getBool("ScrapeVideos"))
		{
			auto art = ArcadeDB::findMedia(game, "video");
			if (!art.empty())
				result.urls[MetaDataId::Video] = ScraperSearchItem(art);
		}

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
