// Compares the rules of the RomM media cache/worker lot with the C++ code they replaced (reference/), on made-up
// queues, metadata states, worker decisions, download traces and media paths. Built with -DES_TESTS=ON, run with
// ctest.

#include "es_rust.h"
#include "es_rust_romm_media_rules.h"
#include "es_rust_romm_work.h"
#include "reference/OldMediaCacheRules.h"
#include "romm/RommFetchPlan.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <functional>
#include <limits>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	EsText view(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	void appendText(void* out, const uint8_t* data, size_t length) noexcept
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	std::string mediaPath(const std::string& url)
	{
		std::string path;
		es_romm_media_path(view(url), &path, appendText);
		return path;
	}

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for %s\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20270101);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned long long>(limit));
	}

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[below(static_cast<int>(list.size()))];
	}

	struct DemandPlace
	{
		bool isNew;
		size_t place;
	};

	void addDemandPlace(void* out, bool isNew, size_t place) noexcept
	{
		static_cast<std::vector<DemandPlace>*>(out)->push_back({ isNew, place });
	}

	std::vector<std::string> rustDemandQueue(const std::vector<std::string>& queue, const std::string& path)
	{
		std::vector<EsText> views;
		views.reserve(queue.size());
		for (const std::string& item : queue)
			views.push_back(view(item));
		std::vector<DemandPlace> order;
		es_romm_media_demand_order({ views.data(), views.size() }, view(path), &order, addDemandPlace);

		std::vector<std::string> result;
		for (const DemandPlace& place : order)
		{
			if (place.isNew)
				result.push_back(path);
			else if (place.place < queue.size())
				result.push_back(queue[place.place]);
		}
		return result;
	}

	std::string join(const std::vector<std::string>& items)
	{
		std::string text;
		for (const std::string& item : items)
			text += "|" + item;
		return text;
	}

	void compareQueues(const std::vector<std::string>& queue, const std::string& path)
	{
		const std::vector<std::string> oldQueue = OldMediaCacheRules::demandQueue(queue, path);
		const std::vector<std::string> newQueue = rustDemandQueue(queue, path);
		const std::string description = "push " + path + " on " + join(queue);
		CHECK(join(newQueue) == join(oldQueue), description);
	}

	void testDemandQueue()
	{
		CHECK(es_romm_media_demand_limit() == 50, "demand limit");
		compareQueues({}, "a");
		compareQueues({ "a", "b", "c" }, "b");
		compareQueues({ "a", "b", "a", "c" }, "a");
		compareQueues({ "a", "b" }, "c");

		std::vector<std::string> full;
		for (int i = 0; i < 60; ++i)
			full.push_back("game" + std::to_string(i));
		compareQueues(full, "new");
		compareQueues(full, "game59");
		compareQueues(full, "game0");
		// More than the limit already queued: the oldest still leave
		compareQueues(full, "new2");

		std::vector<std::string> queue;
		for (int step = 0; step < 3000; ++step)
		{
			const std::string path = "game" + std::to_string(below(80));
			compareQueues(queue, path);
			queue = OldMediaCacheRules::demandQueue(queue, path);
		}
		CHECK(queue.size() <= 50, "queue cap");
	}

	void testApplyMetadata()
	{
		for (int type = -1; type <= 19; ++type)
			for (int imageIndex = -2; imageIndex <= 19; ++imageIndex)
				for (int flags = 0; flags < 4; ++flags)
				{
					const bool imageOnly = (flags & 1) != 0;
					const bool hasImage = (flags & 2) != 0;
					const uint8_t now = es_romm_media_apply_target(type, imageIndex, imageOnly, hasImage);
					const uint8_t old = OldMediaCacheRules::applyTarget(type, imageIndex, imageOnly, hasImage);
					CHECK(now == old, "type " + std::to_string(type) + " image " + std::to_string(imageIndex) + " only " + std::to_string(imageOnly) + " has " + std::to_string(hasImage));
				}
	}

	std::string randomUrl()
	{
		static const char* const pieces[] = { "/", "api", "/api/", "roms", "assets", "/assets/romm/resources",
			"/assets/romm/resources/", "1", ".png", "?ts=2026-10-14 23:49:27", "http://", "https://", "http://example.test/a.png",
			"https://example.test/a.png", "%20", "\xc3\xa9", " ", ":", "?", "&", "\\", "..", "a", "b", ".mp4" };
		std::string url;
		for (int count = below(9); count > 0; --count)
			url += pieces[below(static_cast<int>(sizeof(pieces) / sizeof(pieces[0])))];
		return url;
	}

	void testWorkerDecisions()
	{
		for (int flags = 0; flags < 4; ++flags)
		{
			const bool stopped = (flags & 1) != 0;
			const bool exists = (flags & 2) != 0;
			CHECK(es_romm_media_worker_step(stopped, exists) == OldMediaCacheRules::workerStep(stopped, exists),
			    "worker step");
			CHECK(es_romm_media_worker_result(!stopped, exists) == OldMediaCacheRules::workerResult(!stopped, exists),
			    "worker result");
		}

		const std::string servers[] = { "", "https://romm.test", "https://romm.test/", "http://192.168.1.2:8080", "same" };
		for (const std::string& configured : servers)
			for (const std::string& request : servers)
				for (bool usable : { false, true })
				{
					const bool now = es_romm_media_worker_accepts_request(usable, view(configured), view(request));
					const bool old = OldMediaCacheRules::workerAcceptsRequest(usable, configured, request);
					CHECK(now == old, configured + " vs " + request);
				}

		for (int count = 0; count < 200; ++count)
		{
			const std::string configured = randomUrl();
			const std::string request = below(3) == 0 ? configured : randomUrl();
			const bool usable = below(2) == 0;
			CHECK(es_romm_media_worker_accepts_request(usable, view(configured), view(request)) ==
			        OldMediaCacheRules::workerAcceptsRequest(usable, configured, request),
			    "random worker accept");
		}
	}

	std::string simulateSyncOld(uint64_t initialProjected, uint64_t admit, bool cancelled,
	    const std::vector<std::pair<bool, bool>>& jobs, const std::vector<std::pair<uint8_t, uint64_t>>& results)
	{
		// results: (kind: 0 ok, 1 cancelled failure, 2 failure, 3... -> bit 0 ok, bit 1 cancelled), size
		int done = 0, fetched = 0, failures = 0;
		uint64_t projected = initialProjected;
		bool stopMedia = false;
		const int total = static_cast<int>(jobs.size());
		std::string trace;
		for (size_t at = 0; at < jobs.size(); ++at)
		{
			const auto [fetches, ignored] = jobs[at];
			(void)ignored;
			if (cancelled)
			{
				stopMedia = true;
				trace += "cancel;";
				continue;
			}
			if (!fetches)
			{
				trace += "off;";
				continue;
			}
			if (projected >= admit)
			{
				trace += "admit;";
				continue;
			}
			const int n = ++done;
			if (n == 1 || n % 10 == 0 || n == total)
				trace += "status" + std::to_string(n) + "/" + std::to_string(total) + ";";
			const bool ok = (results[at].first & 1) != 0;
			const bool wasCancelled = (results[at].first & 2) != 0;
			if (ok)
			{
				++fetched;
				projected += results[at].second;
				trace += "ok;";
			}
			else if (!wasCancelled)
			{
				const int failed = ++failures;
				if (failed >= 20 && fetched == 0)
				{
					trace += "stopfail;";
					stopMedia = true;
				}
				else
					trace += "fail;";
			}
			else
				trace += "cancelled;";
		}
		if (fetched > 0)
			trace += "notify;";
		trace += "done=" + std::to_string(done) + ",fetched=" + std::to_string(fetched) +
		    ",failures=" + std::to_string(failures) + ",projected=" + std::to_string(projected) +
		    ",stop=" + std::to_string(stopMedia);
		return trace;
	}

	std::string simulateSyncNew(uint64_t initialProjected, uint64_t admit, bool cancelled,
	    const std::vector<std::pair<bool, bool>>& jobs, const std::vector<std::pair<uint8_t, uint64_t>>& results)
	{
		int done = 0, fetched = 0, failures = 0;
		uint64_t projected = initialProjected;
		bool stopMedia = false;
		const int total = static_cast<int>(jobs.size());
		std::string trace;
		for (size_t at = 0; at < jobs.size(); ++at)
		{
			const bool fetches = jobs[at].first;
			const uint8_t start = es_romm_sync_media_start(cancelled, fetches, projected, admit);
			if (start == 0)
			{
				stopMedia = true;
				trace += "cancel;";
				continue;
			}
			if (start == 1)
			{
				trace += fetches ? "admit;" : "off;";
				continue;
			}
			const int n = ++done;
			if (es_romm_sync_media_progress(n, total))
				trace += "status" + std::to_string(n) + "/" + std::to_string(total) + ";";
			const bool ok = (results[at].first & 1) != 0;
			const bool wasCancelled = (results[at].first & 2) != 0;
			if (ok)
			{
				++fetched;
				projected += results[at].second;
				trace += "ok;";
			}
			else if (!wasCancelled)
			{
				const int failed = ++failures;
				if (es_romm_sync_media_failures_stop(failed, fetched))
				{
					trace += "stopfail;";
					stopMedia = true;
				}
				else
					trace += "fail;";
			}
			else
				trace += "cancelled;";
		}
		if (es_romm_sync_media_notifies(fetched))
			trace += "notify;";
		trace += "done=" + std::to_string(done) + ",fetched=" + std::to_string(fetched) +
		    ",failures=" + std::to_string(failures) + ",projected=" + std::to_string(projected) +
		    ",stop=" + std::to_string(stopMedia);
		return trace;
	}

	void testSyncMedia()
	{
		CHECK(es_romm_sync_media_failure_limit() == OldMediaCacheRules::syncMediaFailureLimit(), "failure limit");
		const uint64_t budgets[] = { 0, 1, 10, 1000, std::numeric_limits<uint64_t>::max() - 1,
			std::numeric_limits<uint64_t>::max() };
		for (uint64_t admit : budgets)
			for (uint64_t projected : budgets)
				for (int flags = 0; flags < 4; ++flags)
				{
					const bool cancelled = (flags & 1) != 0;
					const bool fetches = (flags & 2) != 0;
					const uint8_t now = es_romm_sync_media_start(cancelled, fetches, projected, admit);
					const uint8_t old = OldMediaCacheRules::syncMediaStart(cancelled, fetches, projected, admit);
					CHECK(now == old, "sync start");
				}
		for (int done = -2; done <= 120; ++done)
			for (int total : { -1, 0, 1, 2, 10, 20, 50, 60, 120 })
			{
				if (total > 0 && done > total && done != 0)
					continue;
				CHECK(es_romm_sync_media_progress(done, total) ==
				        OldMediaCacheRules::syncMediaProgress(done, total),
				    "progress " + std::to_string(done) + "/" + std::to_string(total));
			}
		for (int failuresCount = -1; failuresCount <= 30; ++failuresCount)
			for (int fetched = -1; fetched <= 3; ++fetched)
				CHECK(es_romm_sync_media_failures_stop(failuresCount, fetched) ==
				        OldMediaCacheRules::syncMediaFailuresStop(failuresCount, fetched),
				    "failures stop");
		for (int fetched = -5; fetched <= 5; ++fetched)
			CHECK(es_romm_sync_media_notifies(fetched) == OldMediaCacheRules::syncMediaNotifies(fetched),
			    "notifies");

		for (int round = 0; round < 400; ++round)
		{
			const int count = 1 + below(60);
			std::vector<std::pair<bool, bool>> jobs;
			std::vector<std::pair<uint8_t, uint64_t>> results;
			for (int at = 0; at < count; ++at)
			{
				jobs.push_back({ below(5) != 0, false });
				const uint8_t kinds[] = { 0, 1, 2 };   // failure, ok, cancelled failure
				const uint8_t kind = kinds[below(3)];
				const uint64_t size = below(10) == 0 ? 0 : static_cast<uint64_t>(below(40)) * 1024 * 1024;
				results.push_back({ kind, size });
			}
			// Make both branches of the failure threshold reachable
			if (round % 8 == 0)
			{
				for (auto& job : jobs)
					job.first = true;
				for (auto& result : results)
					result.first = 0;   // failure
			}
			const uint64_t admit = static_cast<uint64_t>(below(20)) * 1024 * 1024;
			const uint64_t projected = static_cast<uint64_t>(below(20)) * 1024 * 1024;
			const bool cancelled = below(10) == 0;
			const std::string oldTrace = simulateSyncOld(projected, admit, cancelled, jobs, results);
			const std::string newTrace = simulateSyncNew(projected, admit, cancelled, jobs, results);
			CHECK(oldTrace == newTrace, "sync trace\n" + oldTrace + "\n" + newTrace);
		}
		// Explicit thresholds: 19 failures continue, the 20th stops when nothing was fetched; with a fetched
		// file the failures never stop the run
		{
			std::vector<std::pair<bool, bool>> jobs(25, { true, false });
			std::vector<std::pair<uint8_t, uint64_t>> results(25, { 0, 0 });
			CHECK(simulateSyncOld(0, 1000, false, jobs, results) ==
			        simulateSyncNew(0, 1000, false, jobs, results),
			    "20 failures");
			results[0] = { 1, 100 };
			CHECK(simulateSyncOld(0, 1000, false, jobs, results) ==
			        simulateSyncNew(0, 1000, false, jobs, results),
			    "20 failures after a fetched file");
		}
	}

	void testBackgroundWork()
	{
		const double specials[] = { -1.0, -0.0, 0.0, 0.25, 0.5, 0.75, 1.0, 2.0, 3.0, 4.0, 6.0, 12.0,
			std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity() };
		for (int cores = -5; cores <= 40; ++cores)
		{
			for (double load : specials)
				CHECK(es_romm_background_workers(cores, load) ==
				        OldMediaCacheRules::backgroundWorkers(cores, load),
				    "workers " + std::to_string(cores) + " load " + std::to_string(load));
			for (int step = 0; step <= 40; ++step)
			{
				const double base = std::max(1, cores) * (step / 32.0);
				CHECK(es_romm_background_workers(cores, base) ==
				        OldMediaCacheRules::backgroundWorkers(cores, base),
				    "workers boundary " + std::to_string(cores) + " load " + std::to_string(base));
			}
		}
		for (int round = 0; round < 1000; ++round)
		{
			const int cores = below(64) - 4;
			const double load = (below(200) - 20) / 10.0;
			CHECK(es_romm_background_workers(cores, load) ==
			        OldMediaCacheRules::backgroundWorkers(cores, load),
			    "random workers");
		}

		const size_t counts[] = { 0, 1, 2, 3, 10, 1000, std::numeric_limits<size_t>::max() };
		for (size_t count : counts)
			for (int workers = -3; workers <= 8; ++workers)
				CHECK(es_romm_run_workers(count, workers) == OldMediaCacheRules::runWorkers(count, workers),
				    "run workers " + std::to_string(count) + " x " + std::to_string(workers));
		for (int flags = 0; flags < 16; ++flags)
		{
			const bool gameRunning = (flags & 1) != 0;
			const bool paused = (flags & 2) != 0;
			const bool stop = (flags & 4) != 0;
			const bool aborted = (flags & 8) != 0;
			CHECK(es_romm_wait_for_game(gameRunning, paused, stop, aborted) ==
			        OldMediaCacheRules::waitsForGame(gameRunning, paused, stop, aborted),
			    "wait for game");
		}
		for (int flags = 0; flags < 4; ++flags)
		{
			const bool stop = (flags & 1) != 0;
			const bool aborted = (flags & 2) != 0;
			CHECK(es_romm_work_continues(stop, aborted) == OldMediaCacheRules::workContinues(stop, aborted),
			    "work continues");
		}
		for (size_t count : counts)
			for (size_t index : { size_t(0), size_t(1), size_t(2), count, count + 1 })
				CHECK(es_romm_work_is_item(index, count) == OldMediaCacheRules::isWorkItem(index, count),
				    "is work item");
	}

	void testMediaPaths()
	{
		const std::string fixed[] = { "", "/", "/api/", "/api/roms/1/content/a", "/api/", "/api",
			"assets/1/a.png", "/assets/romm/resources/1/a.png", "assets/romm/resources/1/a.png",
			"http://example.test/a.png", "https://example.test/a.png", "/assets/romm/resources/a b.png?ts=1 2",
			"/assets/romm/resources/1/a.png?ts=2026-10-14 23:49:27", "a b/\xc3\xa9.png" };
		for (const std::string& url : fixed)
			CHECK(mediaPath(url) == OldMediaCacheRules::mediaDownloadPath(url), url);
		for (int at = 0; at < 5000; ++at)
		{
			const std::string url = randomUrl();
			CHECK(mediaPath(url) == OldMediaCacheRules::mediaDownloadPath(url), url);
		}
	}

	// About one path in three is there
	bool isThere(const std::string& path)
	{
		return std::hash<std::string>{}(path) % 3 == 0;
	}

	bool isThereText(EsText path)
	{
		return isThere(std::string(reinterpret_cast<const char*>(path.data), path.length));
	}

	constexpr int TYPES = 18;

	// What a game has for each type: a folder, and a file that may be unknown
	struct GameMedias
	{
		std::vector<std::string> directories, files, urls;
		GameMedias()
		{
			for (int type = 0; type < TYPES; ++type)
			{
				directories.push_back("/home/player/.cache/romm/medias of the type " + std::to_string(type));
				files.push_back(below(4) == 0 ? "" : "a long name of a file " + std::to_string(below(100000)) + ".png");
				urls.push_back(randomUrl());
			}
		}
	};

	// The types come sorted by how much they matter, and only the wanted ones: their places are not their numbers
	void testMissingTypes()
	{
		for (int round = 0; round < 3000; ++round)
		{
			const GameMedias game;
			std::vector<int32_t> types;
			for (int32_t type = 0; type < TYPES; ++type)
				if (below(2) == 0)
					types.push_back(type);
			std::shuffle(types.begin(), types.end(), generator);

			std::vector<EsText> directories, files;
			for (const int32_t type : types)
			{
				directories.push_back(view(game.directories[type]));
				files.push_back(view(game.files[type]));
			}
			std::vector<int32_t> missing;
			es_romm_media_missing_types(types.data(), types.size(), { directories.data(), directories.size() }, { files.data(), files.size() },
			    isThereText, &missing, [](void* out, int32_t kind)
			    { static_cast<std::vector<int32_t>*>(out)->push_back(kind); });
			CHECK(missing == OldMediaCacheRules::missingTypes(types, game.directories, game.files, isThere), "round " + std::to_string(round));
		}
	}

	// The texts of the plan are read after the call that gave them
	void testFetchedWithRom()
	{
		for (int round = 0; round < 3000; ++round)
		{
			const GameMedias game;
			std::vector<uint8_t> wanted;
			for (int type = 0; type < TYPES; ++type)
				wanted.push_back(below(3) == 0 ? 0 : 1);
			const bool fresh = below(2) == 0;

			std::vector<std::string> fetched;
			for (const Romm::FetchMedia& item : Romm::fetchPlan(game.directories, game.files, game.urls, wanted, fresh, isThereText))
				fetched.push_back(std::to_string(item.media) + "|" + item.directory + "|" + item.file + "|" + item.path + "|" + (item.removeFirst ? "1" : "0"));
			CHECK(fetched == OldMediaCacheRules::fetchedWithRom(game.directories, game.files, game.urls, wanted, fresh, isThere), "round " + std::to_string(round));
		}
	}
}   // namespace

int main()
{
	testDemandQueue();
	testApplyMetadata();
	testWorkerDecisions();
	testSyncMedia();
	testBackgroundWork();
	testMediaPaths();
	testMissingTypes();
	testFetchedWithRom();
	std::printf(failures == 0 ? "all tests passed\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
