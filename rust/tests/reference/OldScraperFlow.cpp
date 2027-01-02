// The old C++ rules of the scrape flow, copied from the files and commits named below.
// Plain structures replace FileData and the members of the old classes.

#include "reference/OldScraperFlow.h"

#include <ctime>

namespace OldScraperFlow
{
	// es-app/src/scrapers/ThreadedScraper.cpp at tag v4.0.0 (991edc886), ThreadedScraper::updateUI
	Progress progress(int total, size_t queued, size_t threads)
	{
		int remaining = total + 1 - queued - threads;
		if (remaining < 0)
			remaining = 0;

		int percentDone = remaining * 100 / (total + 1);
		return { remaining, percentDone };
	}

	// es-app/src/scrapers/ThreadedScraper.cpp at tag v4.0.0 (991edc886), ThreadedScraper::start
	int threadCount(int threadCount)
	{
		if (threadCount == 0)
			threadCount = 1;

		return threadCount;
	}

	// es-app/src/scrapers/ThreadedScraper.cpp at tag v4.0.0 (991edc886), ThreadedScraper::processError
	bool isFatalError(int status)
	{
		// HttpReq::REQ_430_TOOMANYSCRAPS, REQ_430_TOOMANYFAILURES, REQ_426_BLACKLISTED,
		// REQ_FILESTREAM_ERROR, REQ_426_SERVERMAINTENANCE, REQ_403_BADLOGIN, REQ_401_FORBIDDEN.
		return status == 430 || status == 431 || status == 426 || status == 4 || status == 423 || status == 403 || status == 401;
	}

	// es-app/src/scrapers/ThreadedScraper.cpp at tag v4.0.0 (991edc886), ThreadedScraper::formatGameName
	std::string gameName(const std::string& system, const std::string& name)
	{
		return "[" + system + "] " + name;
	}

	// es-app/src/scrapers/ScraperSearchHandle.cpp at tag v4.0.0 (991edc886), ScraperSearchHandle::update
	SearchHandleStep searchHandleStep(bool isFinished, bool isError, size_t queued, int requestStatus, bool hasResults)
	{
		if (isFinished)
			return Wait;

		if (queued > 0)
		{
			// AsyncHandleStatus: 0 in progress, 1 error, 2 done
			if (requestStatus == 1)
				return Fail;

			if (requestStatus == 2)
			{
				if (hasResults)
					return isError ? Clear : ClearAndDone;
				if (queued == 1)
					return isError ? Pop : PopAndDone;
				return Pop;
			}

			return Wait;
		}

		if (!isError)
			return Done;

		return Wait;
	}

	// es-app/src/scrapers/ThreadedScraper.cpp at tag v4.0.0 (991edc886), ScraperThread::updateState
	SearchResultStep searchResultStep(size_t resultCount, bool hasMedia)
	{
		if (resultCount > 0)
		{
			if (hasMedia)
				return Resolve;
			return Accept;
		}

		return ResultDone;
	}

	// es-app/src/scrapers/HfsDBScraper.cpp and IGDBScraper.cpp at tag v4.0.0 (991edc886), ensureToken,
	// and es-core/src/utils/TimeUtilDateTime.cpp, DateTime::elapsedSecondsSince.
	bool tokenFresh(int64_t now, int64_t issued)
	{
		// Utils::Time::DateTime::now().elapsedSecondsSince(mTokenDate) < 1800
		return std::difftime(static_cast<time_t>(now), static_cast<time_t>(issued)) < 1800;
	}

	// es-app/src/scrapers/HfsDBScraper.cpp and IGDBScraper.cpp at tag v4.0.0 (991edc886), generateRequests:
	// if (!ensureToken()) { if (!params.isManualScrape) throw ...; return; }
	MissingCredentials missingCredentials(bool isManual)
	{
		if (!isManual)
			return Refuse;
		return Ignore;
	}
}   // namespace OldScraperFlow
