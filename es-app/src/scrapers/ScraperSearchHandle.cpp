#include "scrapers/Scraper.h"

#include "utils/StringUtil.h"

// ScraperSearchHandle
ScraperSearchHandle::ScraperSearchHandle()
{
	setStatus(ASYNC_IN_PROGRESS);
}

void ScraperSearchHandle::update()
{
	AsyncHandleStatus requestStatus = ASYNC_IN_PROGRESS;
	if (mStatus != ASYNC_DONE && !mRequestQueue.empty())
		requestStatus = mRequestQueue.front()->status();

	switch (es_scraper_search_handle_step(mStatus == ASYNC_DONE, mStatus == ASYNC_ERROR, mRequestQueue.size(), requestStatus, !mResults.empty()))
	{
	case EsScraperSearchHandleStep::Wait:
		return;
	case EsScraperSearchHandleStep::Fail:
	{
		auto& req = *(mRequestQueue.front());
		setError(req.getErrorCode(), Utils::String::removeHtmlTags(req.getStatusString()));
		while (!mRequestQueue.empty())
			mRequestQueue.pop();
		return;
	}
	case EsScraperSearchHandleStep::Pop:
		mRequestQueue.pop();
		return;
	case EsScraperSearchHandleStep::PopAndDone:
		mRequestQueue.pop();
		setStatus(ASYNC_DONE);
		return;
	case EsScraperSearchHandleStep::Clear:
		while (!mRequestQueue.empty())
			mRequestQueue.pop();
		return;
	case EsScraperSearchHandleStep::ClearAndDone:
		while (!mRequestQueue.empty())
			mRequestQueue.pop();
		setStatus(ASYNC_DONE);
		return;
	case EsScraperSearchHandleStep::Done:
		setStatus(ASYNC_DONE);
		return;
	}
}
