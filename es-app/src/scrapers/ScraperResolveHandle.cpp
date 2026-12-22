#include "scrapers/Scraper.h"

#include "Log.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"

// metadata resolving stuff
MDResolveHandle::MDResolveHandle(const ScraperSearchResult& result, const ScraperSearchParams& search)
    : mResult(result)
{
	mPercent = -1;

	if (!result.keptName.empty())
		mResult.mdl.set(MetaDataId::Name, result.keptName);

	bool overWriteMedias = Settings::getInstance()->getBool("ScrapeOverWrite") && search.overWriteMedias;

	for (auto& url : result.urls)
	{
		if (url.second.url.empty())
			continue;

		if (!overWriteMedias && Utils::FileSystem::exists(search.game->getMetadata(url.first)))
		{
			mResult.mdl.set(url.first, search.game->getMetadata(url.first));
			if (mResult.urls.find(url.first) != mResult.urls.cend())
				mResult.urls[url.first].url = "";

			continue;
		}

		bool resize = true;

		std::string suffix = "image";
		switch (url.first)
		{
		case MetaDataId::Video:
			suffix = "video";
			resize = false;
			break;
		case MetaDataId::FanArt:
			suffix = "fanart";
			resize = false;
			break;
		case MetaDataId::BoxBack:
			suffix = "boxback";
			resize = false;
			break;
		case MetaDataId::BoxArt:
			suffix = "box";
			resize = false;
			break;
		case MetaDataId::Wheel:
			suffix = "wheel";
			resize = false;
			break;
		case MetaDataId::TitleShot:
			suffix = "titleshot";
			break;
		case MetaDataId::Manual:
			suffix = "manual";
			resize = false;
			break;
		case MetaDataId::Magazine:
			suffix = "magazine";
			resize = false;
			break;
		case MetaDataId::Map:
			suffix = "map";
			resize = false;
			break;
		case MetaDataId::Cartridge:
			suffix = "cartridge";
			break;
		case MetaDataId::Bezel:
			suffix = "bezel";
			resize = false;
			break;
		default:
			break;
		}

		auto ext = url.second.format;
		if (ext.empty())
			ext = Utils::FileSystem::getExtension(url.second.url);

		std::string resourcePath = Scraper::getSaveAsPath(search.game, url.first, ext);

		if (!overWriteMedias && Utils::FileSystem::exists(resourcePath))
		{
			mResult.mdl.set(url.first, resourcePath);
			if (mResult.urls.find(url.first) != mResult.urls.cend())
				mResult.urls[url.first].url = "";

			continue;
		}

		mFuncs.push_back(new ResolvePair(
		    [this, url, resourcePath, resize]
		    {
			    return downloadImageAsync(url.second.url, resourcePath, resize);
		    },
		    [this, url](ImageDownloadHandle* result)
		    {
			    auto finalFile = result->getImageFileName();

			    if (Utils::FileSystem::getFileSize(finalFile) > 0)
				    mResult.mdl.set(url.first, finalFile);

			    if (mResult.urls.find(url.first) != mResult.urls.cend())
				    mResult.urls[url.first].url = "";
		    },
		    suffix, result.mdl.getName()));
	}

	auto it = mFuncs.cbegin();
	if (it == mFuncs.cend())
		setStatus(ASYNC_DONE);
	else
	{
		mSource = (*it)->source;
		mCurrentItem = (*it)->name;
		(*it)->Run();
	}
}

void MDResolveHandle::update()
{
	if (mStatus == ASYNC_DONE || mStatus == ASYNC_ERROR)
		return;

	auto it = mFuncs.cbegin();
	if (it == mFuncs.cend())
	{
		setStatus(ASYNC_DONE);
		return;
	}

	ResolvePair* pPair = (*it);

	if (pPair->handle->status() == ASYNC_IN_PROGRESS)
		mPercent = pPair->handle->getPercent();

	if (pPair->handle->status() == ASYNC_ERROR)
	{
		setError(pPair->handle->getErrorCode(), pPair->handle->getStatusString());
		for (auto fc : mFuncs)
			delete fc;

		return;
	}
	else if (pPair->handle->status() == ASYNC_DONE)
	{
		pPair->onFinished(pPair->handle.get());
		mFuncs.erase(it);
		delete pPair;

		auto next = mFuncs.cbegin();
		if (next != mFuncs.cend())
		{
			mSource = (*next)->source;
			mCurrentItem = (*next)->name;
			(*next)->Run();
		}
	}

	if (mFuncs.empty())
		setStatus(ASYNC_DONE);
}

std::unique_ptr<ImageDownloadHandle> MDResolveHandle::downloadImageAsync(const std::string& url, const std::string& saveAs, bool resize)
{
	LOG(LogDebug) << "downloadImageAsync : " << url << " -> " << saveAs;

	return std::unique_ptr<ImageDownloadHandle>(new ImageDownloadHandle(url, saveAs,
	    resize ? Settings::getInstance()->getInt("ScraperResizeWidth") : 0,
	    resize ? Settings::getInstance()->getInt("ScraperResizeHeight") : 0));
}
