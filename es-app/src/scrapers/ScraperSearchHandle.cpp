#include "scrapers/Scraper.h"

#include "utils/StringUtil.h"

// ScraperSearchHandle
ScraperSearchHandle::ScraperSearchHandle()
{
	setStatus(ASYNC_IN_PROGRESS);
}

void ScraperSearchHandle::update()
{
	if (mStatus == ASYNC_DONE)
		return;

	if (!mRequestQueue.empty())
	{
		// a request can add more requests to the queue while running,
		// so be careful with references into the queue
		auto& req = *(mRequestQueue.front());
		AsyncHandleStatus status = req.status();

		if (status == ASYNC_ERROR)
		{
			// propagate error
			setError(req.getErrorCode(), Utils::String::removeHtmlTags(req.getStatusString()));

			// empty our queue
			while (!mRequestQueue.empty())
				mRequestQueue.pop();

			return;
		}

		// finished this one, see if we have any more
		if (status == ASYNC_DONE)
		{
			// If we have results, exit, else process the next request
			if (mResults.size() > 0)
			{
				while (!mRequestQueue.empty())
					mRequestQueue.pop();
			}
			else
				mRequestQueue.pop();
		}
	}

	// we finished without any errors!
	if (mRequestQueue.empty() && mStatus != ASYNC_ERROR)
	{
		setStatus(ASYNC_DONE);
		return;
	}
}
