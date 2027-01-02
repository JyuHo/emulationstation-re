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
	void addArcadeDbMedia(void* out, uint8_t id, EsText url, EsText format) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(text(url), text(format));
	}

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
		auto settings = Settings::getInstance();
		const std::string imageSource = settings->getString("ScrapperImageSrc");
		// two texts of their own: v4.0.0 read them after their end, and its result changed with the compiler
		const std::string thumbSource = settings->getString("ScrapperThumbSrc");
		const std::string logoSource = settings->getString("ScrapperLogoSrc");
		const EsArcadeDbMediaSettings choices = {
			view(imageSource),
			view(thumbSource),
			view(logoSource),
			settings->getBool("ScrapeTitleShot"),
			settings->getBool("ScrapeVideos"),
		};
		EsText medias[5];
		for (size_t i = 0; i < 5; ++i)
			medias[i] = view(game.medias[i]);
		es_arcade_db_result_media(medias, 5, &choices, &result, addArcadeDbMedia);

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
