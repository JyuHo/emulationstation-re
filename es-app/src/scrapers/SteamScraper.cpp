// Steam scraper: a launcher that names its app id is described directly, any other PC game is first
// searched by name. SteamStoreData reads the answers, this file turns them into scraper results.
#include "scrapers/SteamScraper.h"

#include "FileData.h"
#include "Genres.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "scrapers/SteamStoreData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>

namespace
{
	const std::string ITEMS = "items";
	const size_t MAX_MANUAL_RESULTS = 8;
	const unsigned long long MAX_LAUNCHER_SIZE = 16384;

	std::string itemsUrl(const std::vector<uint32_t>& appIds)
	{
		const std::string language = SteamStore::languageFromLocale(SystemConf::getInstance()->get("system.language"));
		return "https://api.steampowered.com/IStoreBrowseService/GetItems/v1/?input_json=" +
		    HttpReq::urlEncode(SteamStore::itemsRequest(appIds, language));
	}

	// The search is in English, the language of most file names. The results are localized afterwards.
	std::string searchUrl(const std::string& title)
	{
		return "https://store.steampowered.com/api/storesearch/?cc=US&l=english&term=" + HttpReq::urlEncode(title);
	}

	uint32_t launcherAppId(const std::string& path)
	{
		const std::string extension = Utils::String::toLower(Utils::FileSystem::getExtension(path));
		if (extension != ".steam" && extension != ".url" && extension != ".desktop" && extension != ".sh")
			return 0;

		std::string content;
		if (Utils::FileSystem::isRegularFile(path) && Utils::FileSystem::getFileSize(path) <= MAX_LAUNCHER_SIZE)
			content = Utils::FileSystem::readAllText(path);

		// only a .steam file is named after its app: "2048.sh" is a game called 2048
		return SteamStore::appIdFromLauncher(extension == ".steam" ? Utils::FileSystem::getStem(path) : "", content);
	}

	std::string mediaUrl(const SteamStore::Game& game, const std::string& source)
	{
		if (source == "ss")
			return game.screenshot;

		if (source == "box-2D")
			return game.box;

		return source == "fanart" ? game.fanart : "";
	}

	void addMedia(ScraperSearchResult& result, MetaDataId id, const std::string& url, const std::string& extension)
	{
		// the URLs end with "?t=<date>", so the extension cannot be read from them
		if (!url.empty())
			result.urls[id] = ScraperSearchItem(url, extension);
	}

	ScraperSearchResult toResult(const SteamStore::Game& game)
	{
		auto settings = Settings::getInstance();

		ScraperSearchResult result("Steam");
		result.mdl.set(MetaDataId::Name, game.name);
		result.mdl.set(MetaDataId::Desc, game.description);
		result.mdl.set(MetaDataId::Developer, game.developer);
		result.mdl.set(MetaDataId::Publisher, game.publisher);
		result.mdl.set(MetaDataId::Players, game.players);
		result.mdl.set(MetaDataId::Rating, settings->getBool("ScrapeRatings") && game.rating >= 0 ? std::to_string(game.rating) : "-1");

		if (!game.releaseDate.empty())
			result.mdl.set(MetaDataId::ReleaseDate, game.releaseDate);

		if (!game.genre.empty())
		{
			result.mdl.set(MetaDataId::Genre, game.genre);
			Genres::convertGenreToGenreIds(&result.mdl);
		}

		const std::string imageSource = settings->getString("ScrapperImageSrc");
		const std::string boxSource = settings->getString("ScrapperThumbSrc");

		addMedia(result, MetaDataId::Image, mediaUrl(game, imageSource), ".jpg");

		if (boxSource != imageSource)
			addMedia(result, MetaDataId::Thumbnail, mediaUrl(game, boxSource), ".jpg");

		if (!settings->getString("ScrapperLogoSrc").empty())
			addMedia(result, MetaDataId::Marquee, game.logo, ".png");

		if (settings->getBool("ScrapeFanart"))
			addMedia(result, MetaDataId::FanArt, game.fanart, ".jpg");

		if (settings->getBool("ScrapeVideos"))
			addMedia(result, MetaDataId::Video, game.video, ".mp4");

		return result;
	}
}   // namespace

const std::set<Scraper::ScraperMediaSource>& SteamScraper::getSupportedMedias()
{
	static const std::set<ScraperMediaSource> medias = {
		ScraperMediaSource::Screenshot,
		ScraperMediaSource::Box2d,
		ScraperMediaSource::Wheel,
		ScraperMediaSource::FanArt,
		ScraperMediaSource::Video,
		ScraperMediaSource::Ratings
	};

	return medias;
}

bool SteamScraper::isSupportedPlatform(SystemData* system)
{
	return system->hasPlatformId(PlatformIds::PC) || system->hasPlatformId(PlatformIds::MOONLIGHT);
}

// The requests run in order until one gives a result, so the search by name is the fallback of an
// app id the store no longer knows.
void SteamScraper::generateRequests(const ScraperSearchParams& params,
    std::queue<std::unique_ptr<ScraperRequest>>& requests,
    std::vector<ScraperSearchResult>& results)
{
	HttpReqOptions options;
	options.verifySsl = true;
	options.acceptCompressed = true;

	std::string title = params.nameOverride;
	if (title.empty())
	{
		const std::string path = params.game->getPath();
		title = Utils::String::removeParenthesis(Utils::FileSystem::getStem(path));

		if (const uint32_t appId = launcherAppId(path))
		{
			requests.push(std::make_unique<SteamRequest>(results, appId, &options));

			title = params.game->getName();
			if (title == Utils::FileSystem::getStem(path))   // no name yet, only the app id
				return;
		}
	}

	title = Utils::String::trim(Utils::String::replace(title, "_", " "));
	if (!title.empty())
		requests.push(std::make_unique<SteamRequest>(results, title, params.isManualScrape, &options));
}

SteamRequest::SteamRequest(std::vector<ScraperSearchResult>& resultsWrite, uint32_t appId, HttpReqOptions* options)
    : ScraperHttpRequest(resultsWrite, itemsUrl({ appId }), options, false), mAppIds{ appId }, mIsManualScrape(false)
{
}

SteamRequest::SteamRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& title, bool isManualScrape, HttpReqOptions* options)
    : ScraperHttpRequest(resultsWrite, searchUrl(title), options, isManualScrape), mTitle(title), mIsManualScrape(isManualScrape)
{
}

void SteamRequest::preProcess(const std::string& response)
{
	if (mTitle.empty())
		return;

	mAppIds = SteamStore::parseSearch(response, mTitle, mIsManualScrape, mIsManualScrape ? MAX_MANUAL_RESULTS : 1);
	if (!mAppIds.empty())
		mDependencyQueue.push({ ITEMS, itemsUrl(mAppIds) });
}

bool SteamRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	const auto games = SteamStore::parseItems(mTitle.empty() ? response : getDependencyResponse(ITEMS), mAppIds);
	std::transform(games.cbegin(), games.cend(), std::back_inserter(results), toResult);
	return !games.empty();
}
