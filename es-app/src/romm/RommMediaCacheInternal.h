#pragma once
#ifndef ES_APP_ROMM_ROMM_MEDIA_CACHE_INTERNAL_H
#define ES_APP_ROMM_ROMM_MEDIA_CACHE_INTERNAL_H

#include "romm/RommMediaCache.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// State shared by the on-demand media files: the controller (RommMediaCacheDemand.cpp) fills the
// queue from the UI thread, and the worker (RommMediaCacheWorker.cpp) drains it in the background.
// applyFetched runs back on the UI thread to refresh the game that is on screen.
namespace Romm
{
	constexpr unsigned long long MB = 1024ULL * 1024ULL;
	constexpr unsigned long long GB = 1024ULL * MB;

	// Ranking helpers shared by the planner and the sizer: a rough size before the first download of
	// a media type, and the order that decides what stays when the cache is full.
	unsigned long long defaultSize(Media type);
	bool ranksAbove(const MediaItem& a, const MediaItem& b);

	namespace detail
	{
		struct OnDemandRequest
		{
			std::string path;
			RemoteGame remote;
			std::vector<Media> types;   // missing, best first
		};

		struct DemandState
		{
			std::mutex mutex;
			std::condition_variable cv;
			std::deque<OnDemandRequest> queue;
			std::thread thread;
			std::atomic<bool> stop{ false };
			std::string baseUrl;
			std::vector<Media> types;   // fetched from the library, best first
			int image = -1;             // IMAGE SHOWN media index, -1 automatic
		};

		DemandState& demandState();

		// UI thread: the media are in the cache, refresh the game that shows them.
		void applyFetched(const std::string& path, Media type, const std::string& file, int imageIndex);

		// Background thread body, started by onGameShown and stopped by stopOnDemand.
		void onDemandWorker();
	}   // namespace detail
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_MEDIA_CACHE_INTERNAL_H
