#include "scrapers/Scraper.h"

#include "Log.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

// The medias of a game are downloaded one after the other
MDResolveHandle::MDResolveHandle(const ScraperSearchResult& result, const ScraperSearchParams& search)
    : mResult(result), mPercent(-1)
{
	if (!result.keptName.empty())
		mResult.mdl.set(MetaDataId::Name, result.keptName);

	const bool overWriteMedias = Settings::getInstance()->getBool("ScrapeOverWrite") && search.overWriteMedias;

	for (const auto& [id, item] : result.urls)
	{
		if (item.url.empty())
			continue;

		const std::string current = search.game->getMetadata(id);
		if (!overWriteMedias && Utils::FileSystem::exists(current))
		{
			setMedia(id, current);
			continue;
		}

		const std::string extension = item.format.empty() ? Utils::FileSystem::getExtension(item.url) : item.format;
		const std::string path = Scraper::getSaveAsPath(search.game, id, extension);
		if (!overWriteMedias && Utils::FileSystem::exists(path))
			setMedia(id, path);
		else
			mDownloads.push({ id, item.url, path });
	}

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
	const EsMediaPlace place = es_scraper_media_place(download.id);
	const int width = place.isResized ? Settings::getInstance()->getInt("ScraperResizeWidth") : 0;
	const int height = place.isResized ? Settings::getInstance()->getInt("ScraperResizeHeight") : 0;

	LOG(LogDebug) << "MDResolveHandle : " << download.url << " -> " << download.path;
	mCurrentItem = Utils::RustText::text(place.label);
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
