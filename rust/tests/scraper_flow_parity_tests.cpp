// Compares the scrape flow rules in Rust with the C++ code they replaced (reference/), on hostile inputs.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldScraperFlow.h"
#include "utils/RustText.h"

#include <climits>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	int failures = 0;

	void check(bool condition, const char* what, const std::string& context)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "FAILED %s for \"%s\"\n", what, context.c_str());
	}

	std::mt19937_64 generator(20270102);   // always the same data, so a failure can be reproduced

	std::string randomBytes(size_t most)
	{
		static const unsigned char hostile[] = { 0, 1, '\n', '\r', ' ', '%', '\0', 0xC3, 0xA9, 0xFF, 0xFE, 0x7F, 0x80, '[', ']', '-' };
		static const size_t hostileCount = sizeof(hostile) / sizeof(hostile[0]);
		const size_t length = generator() % (most + 1);
		std::string value;
		value.reserve(length);
		for (size_t i = 0; i < length; ++i)
		{
			if (generator() % 3 == 0)
				value.push_back(static_cast<char>(hostile[generator() % hostileCount]));
			else
				value.push_back(static_cast<char>(generator() & 0xFF));
		}
		return value;
	}

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void compareProgress(int total, size_t queued, size_t threads)
	{
		const EsScraperProgress mine = es_scraper_progress(total, queued, threads);
		const OldScraperFlow::Progress old = OldScraperFlow::progress(total, queued, threads);
		const std::string context = std::to_string(total) + "/" + std::to_string(queued) + "/" + std::to_string(threads);
		check(mine.current == old.current, "progress.current", context);
		check(mine.percent == old.percent, "progress.percent", context);
	}

	void compareFlow()
	{
		const bool finish[2] = { false, true };
		const bool error[2] = { false, true };
		const bool results[2] = { false, true };
		const int statuses[] = { INT_MIN, -1000, -1, 0, 1, 2, 3, 200, INT_MAX };
		const size_t queues[] = { 0, 1, 2, 3, 100, static_cast<size_t>(-1) };
		for (bool isFinished : finish)
			for (bool isError : error)
				for (bool hasResults : results)
					for (int status : statuses)
						for (size_t queued : queues)
						{
							const EsScraperSearchHandleStep mine = es_scraper_search_handle_step(isFinished, isError, queued, status, hasResults);
							const OldScraperFlow::SearchHandleStep old = OldScraperFlow::searchHandleStep(isFinished, isError, queued, status, hasResults);
							const std::string context = std::to_string(isFinished) + "/" + std::to_string(isError) + "/" + std::to_string(queued) + "/" + std::to_string(status) + "/" + std::to_string(hasResults);
							check(static_cast<int>(mine) == static_cast<int>(old), "searchHandleStep", context);
						}

		for (size_t count : { size_t(0), size_t(1), size_t(2), size_t(1000), static_cast<size_t>(-1) })
			for (bool hasMedia : { false, true })
			{
				const EsScraperSearchResultStep mine = es_scraper_search_result_step(count, hasMedia);
				const OldScraperFlow::SearchResultStep old = OldScraperFlow::searchResultStep(count, hasMedia);
				const std::string context = std::to_string(count) + "/" + std::to_string(hasMedia);
				check(static_cast<int>(mine) == static_cast<int>(old), "searchResultStep", context);
			}

		for (int status = -100; status <= 600; ++status)
			check(es_scraper_fatal_error(status) == OldScraperFlow::isFatalError(status), "fatalError", std::to_string(status));

		for (int count : { INT_MIN, -1000, -1, 0, 1, 2, 100, INT_MAX })
			check(es_scraper_thread_count(count) == OldScraperFlow::threadCount(count), "threadCount", std::to_string(count));

		for (bool manual : { false, true })
		{
			const EsScraperMissingCredentials mine = es_scraper_missing_credentials(manual);
			const OldScraperFlow::MissingCredentials old = OldScraperFlow::missingCredentials(manual);
			check(static_cast<int>(mine) == static_cast<int>(old), "missingCredentials", std::to_string(manual));
		}

		// 1799 / 1800 / 1801 and values far away, including negative ones
		const int64_t points[] = { -4500000000000000LL, -1000000, -1801, -1800, -1799, -1, 0, 1, 1799, 1800, 1801, 1000000, 4500000000000000LL };
		for (int64_t now : points)
			for (int64_t issued : points)
			{
				const bool mine = es_scraper_token_fresh(now, issued);
				const bool old = OldScraperFlow::tokenFresh(now, issued);
				const std::string context = std::to_string(now) + "/" + std::to_string(issued);
				check(mine == old, "tokenFresh", context);
			}

		for (size_t i = 0; i < 20000; ++i)
		{
			const int64_t now = static_cast<int64_t>(generator() % 4000000000ULL) - 1000000000LL;
			const int64_t issued = now + static_cast<int64_t>(below(4000)) - 2000;
			check(es_scraper_token_fresh(now, issued) == OldScraperFlow::tokenFresh(now, issued), "tokenFresh", std::to_string(now) + "/" + std::to_string(issued));
		}
	}

	void compareNames()
	{
		const std::vector<std::string> fixed = { "", "nes", "a\\b", "\xC3\xA9", "\xFF\xFE" };
		for (const std::string& system : fixed)
			for (const std::string& name : fixed)
			{
				std::string mine;
				es_scraper_game_name(view(system), view(name), &mine, append);
				const std::string old = OldScraperFlow::gameName(system, name);
				check(mine == old, "gameName", system + "/" + name);
			}

		for (int i = 0; i < 5000; ++i)
		{
			std::string system = randomBytes(i % 300 == 0 ? 4096 : 32);
			std::string name = randomBytes(i % 300 == 0 ? 4096 : 32);
			if (i % 17 == 0)
				system.clear();
			if (i % 19 == 0)
				name.clear();
			std::string mine;
			es_scraper_game_name(view(system), view(name), &mine, append);
			const std::string old = OldScraperFlow::gameName(system, name);
			check(mine == old, "gameName", std::to_string(i));
		}
	}
}   // namespace

int main()
{
	// total stays at a valid value: the old expression divides by total + 1
	for (int total = 0; total <= 50; ++total)
	{
		compareProgress(total, 0, 0);
		compareProgress(total, total + 1, 0);
		compareProgress(total, 0, total + 1);
		compareProgress(total, static_cast<size_t>(-1), 0);
		compareProgress(total, 0, static_cast<size_t>(-1));
		compareProgress(total, static_cast<size_t>(-1), static_cast<size_t>(-1));
	}
	compareProgress(1000000, 250000, 4);
	compareProgress(1000000, 0, 0);
	compareProgress(1000000, 1000001, 0);
	for (int i = 0; i < 20000; ++i)
		compareProgress(below(2000), generator() % 4000, generator() % 32);

	compareFlow();
	compareNames();

	if (failures > 0)
		std::fprintf(stderr, "%d differences\n", failures);
	else
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
