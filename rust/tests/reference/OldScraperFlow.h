#pragma once

// The old C++ rules of the scrape flow, copied from the files and commits named in the .cpp.
// Plain structures replace FileData and the members of the old classes.

#include <cstddef>
#include <cstdint>
#include <string>

namespace OldScraperFlow
{
	struct Progress
	{
		int current;
		int percent;
	};

	enum SearchHandleStep
	{
		Wait,
		Fail,
		Pop,
		PopAndDone,
		ClearAndDone,
		Clear,
		Done,
	};

	enum SearchResultStep
	{
		Accept,
		Resolve,
		ResultDone,
	};

	enum MissingCredentials
	{
		Refuse,
		Ignore,
	};

	Progress progress(int total, size_t queued, size_t threads);
	int threadCount(int count);
	bool isFatalError(int status);
	std::string gameName(const std::string& system, const std::string& name);
	SearchHandleStep searchHandleStep(bool isFinished, bool isError, size_t queued, int requestStatus, bool hasResults);
	SearchResultStep searchResultStep(size_t resultCount, bool hasMedia);
	bool tokenFresh(int64_t now, int64_t issued);
	MissingCredentials missingCredentials(bool isManual);
}   // namespace OldScraperFlow
