#include "scrapers/Scraper.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_timer.h>

#define OVERQUOTA_RETRY_DELAY 15000
#define OVERQUOTA_RETRY_COUNT 5

// Polls the request, retries quota errors and fixes the file extension from the
// Content-Type before optionally resizing the downloaded image.
void ImageDownloadHandle::update()
{
	if (mOverQuotaPendingTime > 0)
	{
		int lastTime = SDL_GetTicks();
		if (lastTime - mOverQuotaPendingTime > mOverQuotaRetryDelay)
		{
			mOverQuotaPendingTime = 0;

			LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying";

			std::string url = mRequest->getUrl();
			delete mRequest;
			mRequest = new HttpReq(url, mSavePath);
		}

		return;
	}

	HttpReq::Status status = mRequest->status();

	if (status == HttpReq::REQ_IN_PROGRESS)
		return;

	// ScreenScraper answers 429 with a Retry-After header. Retry a few times,
	// then give up without failing the whole scrape.
	if (status == HttpReq::REQ_429_TOOMANYREQUESTS)
	{
		mRetryCount++;
		if (mRetryCount >= mOverQuotaRetryCount)
		{
			setStatus(ASYNC_DONE);   // Ignore error
			return;
		}

		setStatus(ASYNC_IN_PROGRESS);

		auto retryDelay = mRequest->getResponseHeader("Retry-After");
		if (!retryDelay.empty())
		{
			mOverQuotaRetryCount = 1;
			mOverQuotaRetryDelay = Utils::String::toInteger(retryDelay) * 1000;
		}

		mOverQuotaPendingTime = SDL_GetTicks();
		LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying in " << mOverQuotaRetryDelay << " seconds";
		return;
	}

	// Ignored errors
	if (status == HttpReq::REQ_404_NOTFOUND || status == HttpReq::REQ_IO_ERROR)
	{
		setStatus(ASYNC_DONE);
		return;
	}

	// Blocking errors
	if (status != HttpReq::REQ_SUCCESS)
	{
		setError(status, Utils::String::removeHtmlTags(mRequest->getErrorMsg()));
		return;
	}

	if (status == HttpReq::REQ_SUCCESS && mStatus == ASYNC_IN_PROGRESS)
	{
		std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(mSavePath));

		// Make sure extension is the good one, according to the response 'Content-Type'
		std::string contentType = mRequest->getResponseHeader("Content-Type");
		if (!contentType.empty())
		{
			std::string trueExtension;
			if (Utils::String::startsWith(contentType, "image/"))
			{
				trueExtension = "." + contentType.substr(6);
				if (trueExtension == ".jpeg")
					trueExtension = ".jpg";
				else if (trueExtension == ".svg+xml")
					trueExtension = ".svg";
			}
			else if (Utils::String::startsWith(contentType, "video/"))
			{
				trueExtension = "." + contentType.substr(6);
				if (trueExtension == ".quicktime")
					trueExtension = ".mov";
			}

			if (!trueExtension.empty() && trueExtension != ext)
			{
				auto newFileName = Utils::FileSystem::changeExtension(mSavePath, trueExtension);
				if (Utils::FileSystem::renameFile(mSavePath, newFileName))
				{
					mSavePath = newFileName;
					ext = trueExtension;
				}
			}
		}

		// It's an image ?
		if (mSavePath.find("-fanart") == std::string::npos && mSavePath.find("-bezel") == std::string::npos && mSavePath.find("-map") == std::string::npos && (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".bmp" || ext == ".gif"))
		{
			try
			{
				resizeImage(mSavePath, mMaxWidth, mMaxHeight);
			}
			catch (...)
			{
			}
		}
	}

	setStatus(ASYNC_DONE);
}
