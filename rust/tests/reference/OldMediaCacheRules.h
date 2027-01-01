#pragma once
#ifndef ES_REFERENCE_OLD_MEDIA_CACHE_RULES_H
#define ES_REFERENCE_OLD_MEDIA_CACHE_RULES_H

#include <cstdint>
#include <string>
#include <vector>

// The C++ rules that es-utils/src/romm_media_cache.rs, romm_media_worker.rs and romm_work.rs
// replaced. Used by the parity tests only.
namespace OldMediaCacheRules
{
	// RommMediaCacheDemand.cpp: latest selection first, each game once, up to 50 pending
	std::vector<std::string> demandQueue(std::vector<std::string> queue, const std::string& path);

	// RommMediaCacheApply.cpp: what field of the metadata the fetched media fills
	uint8_t applyTarget(int type, int imageIndex, bool imageOnly, bool hasImage);

	// RommMediaCacheWorker.cpp: request, type and download decisions of the on-demand worker
	bool workerAcceptsRequest(bool usable, const std::string& configuredBaseUrl, const std::string& requestBaseUrl);
	uint8_t workerStep(bool stopped, bool fileExists);
	bool workerResult(bool ok, bool fileExists);

	// RommSyncMedia.cpp: decisions of the media downloads of a synchronization
	uint8_t syncMediaStart(bool cancelled, bool fetches, uint64_t projected, uint64_t admit);
	bool syncMediaProgress(int32_t done, int32_t total);
	int32_t syncMediaFailureLimit();
	bool syncMediaFailuresStop(int32_t failures, int32_t fetched);
	bool syncMediaNotifies(int32_t fetched);

	// RommWork.cpp: background workers and their work queue
	int32_t backgroundWorkers(int32_t cores, double load);
	int32_t runWorkers(size_t count, int32_t workers);
	bool waitsForGame(bool gameRunning, bool paused, bool stop, bool aborted);
	bool workContinues(bool stop, bool aborted);
	bool isWorkItem(size_t index, size_t count);

	// The media download path of the workers: an /api/ path is used as is, the other resources go through coverPath
	std::string mediaDownloadPath(const std::string& url);
}   // namespace OldMediaCacheRules

#endif   // ES_REFERENCE_OLD_MEDIA_CACHE_RULES_H
