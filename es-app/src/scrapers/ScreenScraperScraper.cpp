#include "es_rust.h"
#include "scrapers/ScreenScraper.h"
#include "scrapers/ScraperKeys.h"

#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
#include "utils/RustText.h"
#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include "SystemConf.h"
#include "LangParser.h"
#include "ApiSystem.h"
#include "Genres.h"

#include <algorithm>
#include <cstring>
#include <thread>

using namespace PlatformIds;
using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

#if defined(SCREENSCRAPER_DEV_LOGIN)

namespace
{
	struct HashHost
	{
		FileData* game;
		SystemData* system;
	};

	uint64_t fileSize(void*, EsText path)
	{
		return Utils::FileSystem::getFileSize(text(path));
	}

	bool hasContentFiles(void* host)
	{
		return static_cast<HashHost*>(host)->game->hasContentFiles();
	}

	bool firstContentFile(void* host, void* out, EsAppend append)
	{
		auto content = static_cast<HashHost*>(host)->game->getContentFiles();
		if (content.empty())
			return false;

		const std::string& file = *content.begin();
		append(out, view(file).data, file.size());
		return true;
	}

	bool extractArchives(void* host)
	{
		return static_cast<HashHost*>(host)->system->shouldExtractHashesFromArchives();
	}

	void hashFile(void*, EsText path, bool extract, void* out, EsAppend append)
	{
		const std::string md5 = ApiSystem::getInstance()->getMD5(text(path), extract);
		append(out, view(md5).data, md5.size());
	}

	void addUrl(void* out, EsText url) noexcept
	{
		static_cast<std::vector<std::string>*>(out)->push_back(text(url));
	}

	void addWarning(void* out, size_t index) noexcept
	{
		static_cast<std::vector<size_t>*>(out)->push_back(index);
	}
}   // namespace

bool ScreenScraperScraper::isSupportedPlatform(SystemData* system)
{
	return PlatformIds::isAnyPlatformKnown(PlatformIds::Service::ScreenScraper, system->getPlatformIds());
}

void ScreenScraperScraper::generateRequests(const ScraperSearchParams& params,
    std::queue<std::unique_ptr<ScraperRequest>>& requests,
    std::vector<ScraperSearchResult>& results)
{
	std::string path;
	ScreenScraperRequest::ScreenScraperConfig ssConfig;
	const std::string fileName = params.game->getFileName();

	// FCA Fix for names override not working on Retropie
	if (params.nameOverride.length() == 0)
	{
		path = ssConfig.getGameFileSearchUrl(params.game->getDisplayName(), fileName, Utils::FileSystem::isDirectory(params.game->getPath()));

		const std::string fullPath = params.game->getFullPath();
		const std::string md5 = params.game->getMetadata(MetaDataId::Md5);
		const std::string crc = params.game->getMetadata(MetaDataId::Crc32);
		HashHost host{ params.game, params.system };
		std::string query;
		std::string newMd5;
		const bool hasNewMd5 = es_screen_scraper_file_query(view(path), view(fullPath), view(md5), view(crc), &host, fileSize, hasContentFiles, firstContentFile, extractArchives, hashFile, &query, append, &newMd5, append);
		path = query;
		if (hasNewMd5)
			params.game->setMetadata(MetaDataId::Md5, newMd5);
	}
	else
		path = ssConfig.getGameNameSearchUrl(params.nameOverride);

	auto& platforms = params.system->getPlatformIds();
	std::vector<std::string> numbers;
	std::vector<PlatformId> platformList;
	numbers.reserve(platforms.size());
	for (auto platform : platforms)
	{
		numbers.push_back(getPlatformNumbers(PlatformIds::Service::ScreenScraper, platform));
		platformList.push_back(platform);
	}

	std::vector<EsText> platformNumbers;
	platformNumbers.reserve(numbers.size());
	for (const std::string& number : numbers)
		platformNumbers.push_back(view(number));

	std::vector<std::string> urls;
	std::vector<size_t> warnings;
	es_screen_scraper_platform_requests(view(path), { platformNumbers.data(), platformNumbers.size() }, &urls, addUrl, &warnings, addWarning);
	for (size_t index : warnings)
		LOG(LogWarning) << "ScreenScraper: no support for platform " << getPlatformName(platformList[index]);

	const bool isArcade = params.system->hasPlatformId(PlatformIds::ARCADE) || params.system->hasPlatformId(PlatformIds::NEOGEO);
	for (const std::string& url : urls)
		requests.push(std::unique_ptr<ScraperRequest>(new ScreenScraperRequest(requests, results, url, fileName, params.isManualScrape, isArcade)));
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
		const std::string error = httpreq.getErrorMsg();
		es_screen_scraper_thread_error(view(error), &result, append);
		return -1;
	}

	auto content = httpreq.getContent();
	return es_screen_scraper_usable_threads(view(content));
}

#endif
