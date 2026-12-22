#include "utils/Uri.h"
#include "scrapers/ScreenScraper.h"
#include "scrapers/ScreenScraperPlatformMap.h"
#include "scrapers/ScraperKeys.h"

#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include <pugixml/src/pugixml.hpp>
#include "SystemConf.h"
#include "LangParser.h"
#include "ApiSystem.h"
#include "Genres.h"

#include <algorithm>
#include <cstring>
#include <thread>

// bezel-16-9
// bezel-4-3

using namespace PlatformIds;

#if defined(SCREENSCRAPER_DEV_LOGIN)

const std::set<Scraper::ScraperMediaSource>& ScreenScraperScraper::getSupportedMedias()
{
	static std::set<ScraperMediaSource> mdds = {
		ScraperMediaSource::Screenshot,
		ScraperMediaSource::Box2d,
		ScraperMediaSource::Box3d,
		ScraperMediaSource::Marquee,
		ScraperMediaSource::TitleShot,
		ScraperMediaSource::Video,
		ScraperMediaSource::FanArt,
		ScraperMediaSource::Map,
		ScraperMediaSource::BoxBack,
		ScraperMediaSource::TitleShot,
		ScraperMediaSource::Wheel,
		ScraperMediaSource::WheelHD,
		ScraperMediaSource::Marquee,
		ScraperMediaSource::Mix,
		ScraperMediaSource::Manual,
		ScraperMediaSource::Ratings,
		ScraperMediaSource::PadToKey,
		ScraperMediaSource::Bezel_16_9,
		ScraperMediaSource::Region
	};

	return mdds;
}

bool ScreenScraperScraper::isSupportedPlatform(SystemData* system)
{
	auto& platforms = system->getPlatformIds();

	for (auto platform : platforms)
		if (screenScraperPlatformMap().find(platform) != screenScraperPlatformMap().cend())
			return true;

	return false;
}

void ScreenScraperScraper::generateRequests(const ScraperSearchParams& params,
    std::queue<std::unique_ptr<ScraperRequest>>& requests,
    std::vector<ScraperSearchResult>& results)
{
	std::string path;

	ScreenScraperRequest::ScreenScraperConfig ssConfig;

	// FCA Fix for names override not working on Retropie
	if (params.nameOverride.length() == 0)
	{
		if (Utils::FileSystem::isDirectory(params.game->getPath()))
			path = ssConfig.getGameSearchUrl(params.game->getDisplayName());
		else
			path = ssConfig.getGameSearchUrl(params.game->getFileName());

		path += "&romtype=rom";

		std::string fileNameToHash = params.game->getFullPath();
		auto length = Utils::FileSystem::getFileSize(fileNameToHash);

		if (length > 1024 * 1024 && !params.game->getMetadata(MetaDataId::Md5).empty())   // 1Mb
		{
			path += "&md5=" + Utils::String::toUpper(params.game->getMetadata(MetaDataId::Md5));

			if (!params.game->getMetadata(MetaDataId::Crc32).empty())
				path += "&crc=" + Utils::String::toUpper(params.game->getMetadata(MetaDataId::Crc32));
		}
		else
		{
			if (params.game->hasContentFiles() && Utils::String::toLower(Utils::FileSystem::getExtension(fileNameToHash)) == ".m3u")
			{
				auto content = params.game->getContentFiles();
				if (content.size())
				{
					fileNameToHash = (*content.begin());
					length = Utils::FileSystem::getFileSize(fileNameToHash);
				}
			}

			// Use md5 to search scrapped game
			if (length > 0 && length <= 131072 * 1024)   // 128 Mb max
			{
				std::string md5 = ApiSystem::getInstance()->getMD5(fileNameToHash, params.system->shouldExtractHashesFromArchives());
				if (!md5.empty())
				{
					params.game->setMetadata(MetaDataId::Md5, md5);
					path += "&md5=" + Utils::String::toUpper(md5);

					std::string crc = params.game->getMetadata(MetaDataId::Crc32);
					if (!crc.empty())
						path += "&crc=" + Utils::String::toUpper(params.game->getMetadata(MetaDataId::Crc32));
				}
			}
		}

		path += "&romtaille=" + std::to_string(length);
	}
	else
	{
		std::string name = Utils::String::replace(params.nameOverride, "_", " ");
		name = Utils::String::replace(name, "-", " ");

		path = ssConfig.getGameSearchUrl(name, true);
	}

	auto& platforms = params.system->getPlatformIds();
	std::vector<unsigned short> p_ids;
	bool isArcade = params.system->hasPlatformId(PlatformIds::ARCADE) || params.system->hasPlatformId(PlatformIds::NEOGEO);

	// Get the IDs of each platform from the ScreenScraper list
	for (auto platformIt = platforms.cbegin(); platformIt != platforms.cend(); platformIt++)
	{
		auto mapIt = screenScraperPlatformMap().find(*platformIt);
		if (mapIt != screenScraperPlatformMap().cend())
			p_ids.push_back(mapIt->second);
		else
		{
			LOG(LogWarning) << "ScreenScraper: no support for platform " << getPlatformName(*platformIt);
			// Add the scrape request without a platform/system ID
			requests.push(std::unique_ptr<ScraperRequest>(new ScreenScraperRequest(requests, results, path, params.game->getFileName(), params.isManualScrape, isArcade)));
		}
	}

	// Sort the platform IDs and remove duplicates
	std::sort(p_ids.begin(), p_ids.end());
	auto last = std::unique(p_ids.begin(), p_ids.end());
	p_ids.erase(last, p_ids.end());

	for (auto platform = p_ids.cbegin(); platform != p_ids.cend(); platform++)
	{
		path += "&systemeid=";
		path += HttpReq::urlEncode(std::to_string(*platform));
		requests.push(std::unique_ptr<ScraperRequest>(new ScreenScraperRequest(requests, results, path, params.game->getFileName(), params.isManualScrape, isArcade)));
	}
}

// Process should return false only when we reached a maximum scrap by minute, to retry

int ScreenScraperScraper::getThreadCount(std::string& result)
{
	ScreenScraperRequest::ScreenScraperConfig ssConfig;
	std::string url = ssConfig.getUserInfoUrl();

	HttpReq httpreq(url);
	httpreq.wait();

	if (httpreq.status() != HttpReq::REQ_SUCCESS)
	{
		result = httpreq.getErrorMsg();
		result = Utils::String::trim(Utils::String::replace(result, "<br>", "\r\n"));
		return -1;
	}

	auto content = httpreq.getContent();

	pugi::xml_document doc;
	pugi::xml_parse_result parseResult = doc.load_string(content.c_str());
	if (parseResult)
	{
		auto userInfo = ScreenScraperRequest::processUserInfo(doc);

		// userInfo.maxRequestsPerMin / userInfo.maxthreads;

		if (userInfo.maxthreads > 0)
			return userInfo.maxthreads;
	}

	return 1;
}

#endif
