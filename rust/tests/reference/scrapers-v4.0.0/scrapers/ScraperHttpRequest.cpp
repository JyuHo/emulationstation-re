#include "scrapers/Scraper.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_timer.h>

// When a site is asked again is decided in Rust: rust/es-utils/src/scraper_requests.rs.

ScraperHttpRequest::ScraperHttpRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& url, HttpReqOptions* options, bool isManualScrape)
    : ScraperRequest(resultsWrite), mTries(es_scraper_tries(isManualScrape ? EsScraperAsked::OneGame : EsScraperAsked::Games)), mUrl(url)
{
	if (options != nullptr)
		mOptions = *options;

	send(url);
}

void ScraperHttpRequest::send(const std::string& url)
{
	mRequest = std::make_unique<HttpReq>(url, &mOptions);
}

std::string ScraperHttpRequest::getDependencyResponse(const std::string& id) const
{
	auto it = mResponses.find(id);
	return it == mResponses.cend() ? "" : it->second;
}

void ScraperHttpRequest::update()
{
	const EsScraperStep first = es_scraper_wait(&mTries, SDL_GetTicks());
	if (first == EsScraperStep::AskAgain)
	{
		LOG(LogDebug) << "REQ_429_TOOMANYREQUESTS : Retrying";
		send(mRequest->getUrl());
	}
	if (first != EsScraperStep::Look)
		return;

	const HttpReq::Status status = mRequest->status();
	const std::string retryAfter = mRequest->getResponseHeader("Retry-After");
	switch (es_scraper_next(&mTries, SDL_GetTicks(), isNotFound(status) ? HttpReq::REQ_404_NOTFOUND : status, Utils::RustText::view(retryAfter)))
	{
	case EsScraperStep::Read:
		read();
		break;
	case EsScraperStep::Leave:
		setStatus(ASYNC_DONE);
		break;
	case EsScraperStep::TooMany:
		setError(429, _("Requests limit exceeded"));
		break;
	case EsScraperStep::Fail:
		setError(status, Utils::String::removeHtmlTags(mRequest->getErrorMsg()));
		break;
	default:
		break;
	}
}

// An answer can need other ones, that are asked one after the other. The first one is read at the end
void ScraperHttpRequest::read()
{
	const std::string body = mRequest->getContent();
	mResponses[mDependencyId] = body;

	if (mDependencyId.empty())
		preProcess(body);

	if (!mDependencyQueue.empty())
	{
		const auto [id, url] = mDependencyQueue.front();
		mDependencyQueue.pop();
		mDependencyId = id;
		send(url);
		return;
	}

	setStatus(ASYNC_DONE);   // if process() has an error, status will be changed to ASYNC_ERROR
	process(mResponses[""], mResults);
}
