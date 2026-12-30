// IGDB scraper: PlatformIds maps ES platforms to IGDB platform ids, the token is renewed with
// the Twitch client-credentials flow, and the JSON answers are turned into metadata and artwork
// URLs. Every field of an answer is optional: IGDBData gives an empty text for a missing one.
#include "scrapers/IGDBData.h"
#include "scrapers/IGDBScraper.h"
#include <exception>
#include <map>
#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
#include "Genres.h"
#include "SystemConf.h"
#include "ApiSystem.h"
#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"

using namespace PlatformIds;

const std::set<Scraper::ScraperMediaSource>& IGDBScraper::getSupportedMedias()
{
	static std::set<ScraperMediaSource> mdds =
	{
		ScraperMediaSource::Screenshot,
		ScraperMediaSource::Box2d,
		ScraperMediaSource::FanArt
	};

	return mdds;
}

// The token is asked again half an hour after its last use. False without the keys of the player.
bool IGDBScraper::ensureToken()
{
	if (!mToken.empty() && Utils::Time::DateTime::now().elapsedSecondsSince(mTokenDate) < 1800) // make Token expire after 30mn
		return true;

	mToken = "";

	if (Settings::getInstance()->getString("IGDBClientID").empty() || Settings::getInstance()->getString("IGDBSecret").empty())
		return false;

	HttpReqOptions options;
	options.customHeaders.push_back("Content-Type: application/x-www-form-urlencoded");
	options.dataToPost = "client_id=" + Settings::getInstance()->getString("IGDBClientID") + "&client_secret=" + Settings::getInstance()->getString("IGDBSecret") + "&grant_type=client_credentials";

	HttpReq request("https://id.twitch.tv/oauth2/token", &options);
	if (request.wait())
	{
		mToken = IGDB::parseToken(request.getContent());
		return !mToken.empty();
	}

	return false;
}

// One request for each IGDB platform of the system, or one without platform when it has none.
void IGDBScraper::generateRequests(const ScraperSearchParams& params, std::queue<std::unique_ptr<ScraperRequest>>& requests, std::vector<ScraperSearchResult>& results)
{
	if (!ensureToken())
	{
		if (!params.isManualScrape)
			throw std::runtime_error(_("INVALID CREDENTIALS"));

		return;
	}

	mTokenDate = Utils::Time::DateTime::now();

	std::string cleanName = params.nameOverride;
	if (cleanName.empty())
		cleanName = Utils::String::removeParenthesis(Utils::FileSystem::getStem(params.game->getPath()));

	std::string data = "fields id, name, platforms.name, genres.name, game_modes.name, multiplayer_modes.offlinemax, release_dates.date, release_dates.region, release_dates.platform, cover.*, screenshots.*, artworks.*, url, summary, aggregated_rating, involved_companies.company.name, involved_companies.developer, involved_companies.publisher ;";
	data += " search \"" + cleanName + "\";" +
	data += " limit 10;";

	std::string url = "https://api.igdb.com/v4/games";

	HttpReqOptions tokenAuth;
	tokenAuth.customHeaders.push_back("Client-ID: " + Settings::getInstance()->getString("IGDBClientID"));
	tokenAuth.customHeaders.push_back("Authorization: Bearer " + mToken);
	tokenAuth.customHeaders.push_back("ContentType: text/plain");
	tokenAuth.customHeaders.push_back("Accept: application/json");

	auto& platforms = params.system->getPlatformIds();
	if (!platforms.empty())
	{
		for (auto platform : platforms)
		{
			for (const auto& plaformId : Utils::String::split(getPlatformNumbers(PlatformIds::Service::IGDB, platform), ',', true))
			{
				HttpReqOptions options = tokenAuth;
				options.dataToPost = data + " where release_dates.platform = " + plaformId + ";";
				requests.push(std::unique_ptr<ScraperRequest>(new IGDBRequest(results, url, &options, params.system->hasPlatformId(PlatformIds::ARCADE), params.isManualScrape)));
			}
		}
	}

	if (requests.size() == 0)
	{
		HttpReqOptions options = tokenAuth;
		options.dataToPost = data;
		requests.push(std::unique_ptr<ScraperRequest>(new IGDBRequest(results, url, &options, params.system->hasPlatformId(PlatformIds::ARCADE), params.isManualScrape)));
	}	
}

bool IGDBScraper::isSupportedPlatform(SystemData* system)
{
	return PlatformIds::isAnyPlatformKnown(PlatformIds::Service::IGDB, system->getPlatformIds());
}

static void addIgdbField(void* out, uint8_t id, EsText value) noexcept
{
	static_cast<ScraperSearchResult*>(out)->mdl.set(static_cast<MetaDataId>(id), Utils::RustText::text(value));
}

static void addIgdbMedia(void* out, uint8_t id, EsText url) noexcept
{
	ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
	result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(Utils::RustText::text(url));
}

// The name and the companies become metadata. The settings can leave the artwork out.
static ScraperSearchResult toResult(const IGDB::Game& game)
{
	const EsIgdbGame values = {
		Utils::RustText::view(game.name),
		Utils::RustText::view(game.description),
		Utils::RustText::view(game.developer),
		Utils::RustText::view(game.publisher),
		Utils::RustText::view(game.cover),
		Utils::RustText::view(game.screenshot),
		Utils::RustText::view(game.fanart),
	};
	ScraperSearchResult result("IGDB");
	es_igdb_result_fields(&values, &result, addIgdbField);
	es_igdb_result_media(&values, Settings::getInstance()->getBool("ScrapeFanart"), &result, addIgdbMedia);
	return result;
}

// Process should return false only when we reached a maximum scrap by minute, to retry
bool IGDBRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	std::string error;
	switch (IGDB::checkGames(response, error))
	{
	case IGDB::Answer::Right:
		break;

	case IGDB::Answer::Unreadable:
		error = "IGDBRequest - Error parsing JSON. \n\t" + error;
		setError(error);
		LOG(LogError) << error;
		return false;

	case IGDB::Answer::NoGames:
		LOG(LogWarning) << "IGDBRequest - Response is not valid.\n";
		return false;
	}

	for (const IGDB::Game& game : IGDB::parseGames(response))
		results.push_back(toResult(game));

	return true;
}
