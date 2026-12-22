#include "scrapers/Scraper.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_timer.h>

#define OVERQUOTA_RETRY_DELAY 15000
#define OVERQUOTA_RETRY_COUNT 5

// ScraperHttpRequest
ScraperHttpRequest::ScraperHttpRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& url, HttpReqOptions* options, bool isManualScrape)
    : ScraperRequest(resultsWrite), mIsManualScrape(isManualScrape)
{
	setStatus(ASYNC_IN_PROGRESS);

	if (options != nullptr)
		mOptions = *options;

	mRequest = new HttpReq(url, &mOptions);
	mUrl = url;
	mRetryCount = 0;
	mOverQuotaPendingTime = 0;
	mOverQuotaRetryDelay = OVERQUOTA_RETRY_DELAY;
	mOverQuotaRetryCount = OVERQUOTA_RETRY_COUNT;
}

ScraperHttpRequest::~ScraperHttpRequest()
{
	delete mRequest;
}

std::string ScraperHttpRequest::getDependencyResponse(const std::string& id) const
{
	auto it = mResponses.find(id);
	if (it == mResponses.cend())
		return "";

	return it->second;
}

void ScraperHttpRequest::update()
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
			mRequest = new HttpReq(url, &mOptions);
		}

		return;
	}

	HttpReq::Status status = mRequest->status();

	// not ready yet
	if (status == HttpReq::REQ_IN_PROGRESS)
		return;

	if (status == HttpReq::REQ_SUCCESS)
	{
		std::string body = mRequest->getContent();
		mResponses[mDependencyId] = body;

		if (mDependencyId.empty())
			preProcess(body);

		if (!mDependencyQueue.empty())
		{
			auto item = mDependencyQueue.front();
			mDependencyQueue.pop();

			mDependencyId = item.first;
			std::string url = item.second;
			delete mRequest;
			mRequest = new HttpReq(url, &mOptions);
			return;
		}

		setStatus(ASYNC_DONE);   // if process() has an error, status will be changed to ASYNC_ERROR
		process(mResponses[""], mResults);
		return;
	}

	if (status == HttpReq::REQ_429_TOOMANYREQUESTS)
	{
		mRetryCount++;
		if (mRetryCount >= mOverQuotaRetryCount)
		{
			setStatus(ASYNC_DONE);   // Ignore error
			return;
		}

		auto retryDelay = mRequest->getResponseHeader("Retry-After");
		if (!retryDelay.empty())
			mOverQuotaRetryDelay = Utils::String::toInteger(retryDelay) * 1000;

		// a manual scrape does not wait more than 2 seconds: it shows the error
		if (!retryOn249() && mOverQuotaRetryDelay > 2000)
		{
			setError(429, _("Requests limit exceeded"));
			return;
		}

		setStatus(ASYNC_IN_PROGRESS);

		mOverQuotaPendingTime = SDL_GetTicks();
		LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying in " << mOverQuotaRetryDelay << " seconds";
		return;
	}

	// Ignored errors
	if (isNotFound(status) || status == HttpReq::REQ_IO_ERROR)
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

	// everything else is some sort of error
	LOG(LogError) << "ScraperHttpRequest network error (status: " << status << ") - " << mRequest->getErrorMsg();
	setError(Utils::String::removeHtmlTags(mRequest->getErrorMsg()));
}
