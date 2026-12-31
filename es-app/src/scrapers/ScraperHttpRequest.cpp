#include "scrapers/Scraper.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_timer.h>

// When a site is asked again is decided in Rust: rust/es-utils/src/scraper_requests.rs.

ScraperHttpRequest::ScraperHttpRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& url, HttpReqOptions* options, bool isManualScrape)
    : ScraperRequest(resultsWrite), mTries(es_scraper_tries(isManualScrape ? EsScraperAsked::OneGame : EsScraperAsked::Games)), mDependencies(es_scraper_dependencies_new()), mUrl(url)
{
	if (options != nullptr)
		mOptions = *options;

	send(url);
}

ScraperHttpRequest::~ScraperHttpRequest()
{
	es_scraper_dependencies_free(mDependencies);
}

void ScraperHttpRequest::addDependency(const std::string& id, const std::string& url)
{
	es_scraper_dependencies_add(mDependencies, Utils::RustText::view(id), Utils::RustText::view(url));
}

void ScraperHttpRequest::send(const std::string& url)
{
	mRequest = std::make_unique<HttpReq>(url, &mOptions);
}

std::string ScraperHttpRequest::getDependencyResponse(const std::string& id) const
{
	std::string response;
	es_scraper_dependencies_response(mDependencies, Utils::RustText::view(id), &response, Utils::RustText::append);
	return response;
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
	switch (es_scraper_next(&mTries, SDL_GetTicks(), es_scraper_effective_status(status, isNotFound(status)), Utils::RustText::view(retryAfter)))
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
	if (es_scraper_dependencies_store(mDependencies, Utils::RustText::view(body)))
		preProcess(body);

	std::string url;
	if (es_scraper_dependencies_next(mDependencies, &url, Utils::RustText::append))
	{
		send(url);
		return;
	}

	setStatus(ASYNC_DONE);   // if process() has an error, status will be changed to ASYNC_ERROR
	process(getDependencyResponse(""), mResults);
}
