#include "scrapers/Scraper.h"

#include "Log.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "scrapers/ScraperResolvePlan.h"

using Utils::RustText::text;

// The medias of a game are downloaded one after the other
MDResolveHandle::MDResolveHandle(const ScraperSearchResult& result, const ScraperSearchParams& search)
    : mResult(result), mPercent(-1)
{
	std::vector<ScraperResolvePlan::Download> downloads;
	ScraperResolvePlan::plan(result, search.game, search.overWriteMedias, mResult, downloads);
	for (const auto& download : downloads)
		mDownloads.push({ download.id, download.url, download.path });

	start();
}

void MDResolveHandle::setMedia(MetaDataId id, const std::string& path)
{
	if (!path.empty())
		mResult.mdl.set(id, path);
	mResult.urls[id].url = "";
}

// Starts the first download that is left
void MDResolveHandle::start()
{
	if (mDownloads.empty())
	{
		setStatus(ASYNC_DONE);
		return;
	}

	const Download& download = mDownloads.front();
	auto settings = Settings::getInstance();
	int width = 0;
	int height = 0;
	es_scraper_resize_size(download.id, settings->getInt("ScraperResizeWidth"), settings->getInt("ScraperResizeHeight"), &width, &height);
	const EsMediaPlace place = es_scraper_media_place(download.id);

	LOG(LogDebug) << "MDResolveHandle : " << download.url << " -> " << download.path;
	mCurrentItem = text(place.label);
	mHandle = std::make_unique<ImageDownloadHandle>(download.url, download.path, width, height);
}

void MDResolveHandle::update()
{
	if (mStatus != ASYNC_IN_PROGRESS)
		return;

	switch (mHandle->status())
	{
	case ASYNC_IN_PROGRESS:
		mPercent = mHandle->getPercent();
		break;
	case ASYNC_ERROR:
		setError(mHandle->getErrorCode(), mHandle->getStatusString());
		break;
	case ASYNC_DONE:
		const std::string file = mHandle->getImageFileName();
		setMedia(mDownloads.front().id, Utils::FileSystem::getFileSize(file) > 0 ? file : "");
		mDownloads.pop();
		start();
		break;
	}
}
