#include "scrapers/Scraper.h"

#include "Log.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_timer.h>

// What is asked for, when it is asked again and the name of the file are decided in Rust:
// rust/es-utils/src/scraper_requests.rs.

ImageDownloadHandle::ImageDownloadHandle(const std::string& url, const std::string& path, int maxWidth, int maxHeight)
    : mTries(es_scraper_tries(EsScraperAsked::Media)), mSavePath(path), mMaxWidth(maxWidth), mMaxHeight(maxHeight)
{
	mOptions.outputFilename = path;

	auto send = [](void* out, EsText address, EsText referer)
	{
		auto& handle = *static_cast<ImageDownloadHandle*>(out);
		if (referer.length > 0)
			handle.mOptions.customHeaders.push_back(Utils::RustText::text(referer));
		handle.mRequest = std::make_unique<HttpReq>(Utils::RustText::text(address), &handle.mOptions);
	};
	es_scraper_media_request(Utils::RustText::view(url), Utils::RustText::view(path), maxWidth, maxHeight, this, send);
}

int ImageDownloadHandle::getPercent()
{
	return mRequest->status() == HttpReq::REQ_IN_PROGRESS ? mRequest->getPercent() : -1;
}

void ImageDownloadHandle::update()
{
	const EsScraperStep first = es_scraper_wait(&mTries, SDL_GetTicks());
	if (first == EsScraperStep::AskAgain)
	{
		LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying";
		const std::string url = mRequest->getUrl();
		mRequest.reset();   // before the new one: they write the same file
		mRequest = std::make_unique<HttpReq>(url, &mOptions);
	}
	if (first != EsScraperStep::Look)
		return;

	const HttpReq::Status status = mRequest->status();
	const std::string retryAfter = mRequest->getResponseHeader("Retry-After");
	switch (es_scraper_next(&mTries, SDL_GetTicks(), status, Utils::RustText::view(retryAfter)))
	{
	case EsScraperStep::Read:
		if (mStatus == ASYNC_IN_PROGRESS)
			finish();
		setStatus(ASYNC_DONE);
		break;
	case EsScraperStep::Leave:
		setStatus(ASYNC_DONE);
		break;
	case EsScraperStep::Fail:
		setError(status, Utils::String::removeHtmlTags(mRequest->getErrorMsg()));
		break;
	default:
		break;
	}
}
