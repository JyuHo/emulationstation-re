#include "romm/RommSyncInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "romm/RommMediaCache.h"
#include "romm/RommSync.h"
#include "romm/RommWork.h"
#include "romm/RommSyncRunInternal.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <atomic>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace Romm
{
	// ---------------------------------------------------------------------------------------------
	// Media cache maintenance
	//
	// The sync is the only place that sees both the old and the new snapshot, so it drops the
	// cached copies whose URL changed, then asks RommMediaCache what fits in the configured size.
	// The downloads themselves run beside the save synchronization, at background priority.
	// ---------------------------------------------------------------------------------------------
	void RommSync::syncMedia(SyncContext& ctx)
	{
		const RommConfig& config = ctx.config;
		const std::string& baseUrl = ctx.baseUrl;
		const std::unordered_map<int, CatalogRecord>& records = ctx.records;
		const std::unordered_map<int, CatalogRecord>& previous = ctx.previous;

		// 9. Media of the games not on the device, within the media cache size (RommMediaCache decides
		// what is evicted and downloaded). Shown at the next load of the game lists.
		struct MediaJob
		{
			const CatalogRecord* record;
			Media type;
		};

		std::vector<MediaJob> jobs;
		MediaPlan plan;   // the cache plan, filled below when the run is not cancelled

		if (!sCancel)
		{
			// A file replaced on the server comes with a new URL (its ts changes): drop the cached copy
			std::vector<SyncRun::RecordBacking> previousBacking, recordBacking;
			const std::vector<EsRommSyncSnapshotRecord> previousNative = SyncRun::nativeRecords(previous, previousBacking);
			const std::vector<EsRommSyncSnapshotRecord> recordNative = SyncRun::nativeRecords(records, recordBacking);

			std::vector<std::string> mediaDirs;
			for (auto& m : allMedia())
				mediaDirs.push_back(getMediaCacheDir(baseUrl, m.type));
			const std::vector<EsText> dirViews = Utils::RustText::views(mediaDirs);
			std::vector<std::string> stale;
			es_romm_sync_stale_media(previousNative.data(), previousNative.size(), recordNative.data(), recordNative.size(), { dirViews.data(), dirViews.size() }, [](EsText path) noexcept
			    { return Utils::FileSystem::isDirectory(Utils::RustText::text(path)); }, &stale, [](void* out, EsText path)
			    { static_cast<std::vector<std::string>*>(out)->emplace_back(Utils::RustText::text(path)); });
			for (const auto& file : stale)
				Utils::FileSystem::removeFile(file);

			std::vector<int> gameIds;
			std::set<int> pinned;
			// The games whose media the cache may hold, and the pinned ones
			std::vector<EsText> hiddenViews;
			hiddenViews.reserve(config.hiddenSystems.size());
			for (const auto& system : config.hiddenSystems)
				hiddenViews.push_back(Utils::RustText::view(system));
			std::vector<EsText> collectionViews;
			collectionViews.reserve(config.collections.size());
			for (const auto& key : config.collections)
				collectionViews.push_back(Utils::RustText::view(key));

			std::pair<std::vector<int>*, std::set<int>*> candidateOut{ &gameIds, &pinned };
			const std::string snapshotPath = getCollectionsSnapshotPath(baseUrl);
			es_romm_sync_candidates(recordNative.data(), recordNative.size(), { hiddenViews.data(), hiddenViews.size() }, { collectionViews.data(), collectionViews.size() }, Utils::RustText::view(snapshotPath), nullptr, [](void* /*ctx*/, EsText system, void* out, EsAppend append) noexcept
			    {
				    const std::string path = RommCatalog::getSystemPath(Utils::RustText::text(system));
				    append(out, reinterpret_cast<const uint8_t*>(path.data()), path.size()); }, [](EsText path) noexcept
			    { return Utils::FileSystem::exists(Utils::RustText::text(path), false); }, &candidateOut, [](void* out, int32_t rom, bool isPinned)
			    {
				    auto& [gamesOut, pinnedOut] = *static_cast<std::pair<std::vector<int>*, std::set<int>*>*>(out);
				    if (isPinned)
					    pinnedOut->insert(rom);
				    else
					    gamesOut->push_back(rom); });

			std::vector<const CatalogRecord*> games;
			games.reserve(gameIds.size());
			for (int rom : gameIds)
			{
				auto found = records.find(rom);
				if (found != records.cend())
					games.push_back(&found->second);
			}

			saveViewed();
			plan = planMediaCache(config, games, pinned);

			// Evict first: the downloads then see the space the plan promised them.
			for (auto& file : plan.evict)
				Utils::FileSystem::removeFile(file);

			// A media type turned off between the request and now is simply not downloaded.
			for (auto& item : plan.download)
				if (config.fetchesFromLibrary(item.type))
					jobs.push_back(MediaJob{ item.record, item.type });

			LOG(LogInfo) << "RomM: media cache " << (plan.usage / (1024 * 1024)) << " MB, limit "
			             << (plan.limit == ~0ULL ? std::string("none") : std::to_string(plan.limit / (1024 * 1024)) + " MB")
			             << ", " << plan.evict.size() << " evicted, " << jobs.size() << " to download";
		}

		if (!jobs.empty() && !sCancel)
		{
			int workers = backgroundWorkers();
			LOG(LogInfo) << "RomM: " << jobs.size() << " media files to download, " << workers << " in parallel";

			// The cache folders of the types to download (a new cache has none yet)
			{
				std::set<Media> types;
				for (auto& job : jobs)
					types.insert(job.type);

				for (auto type : types)
					Utils::FileSystem::createDirectory(getMediaCacheDir(baseUrl, type));
			}

			std::atomic<int> done(0), fetched(0), failures(0);
			std::atomic<unsigned long long> projected(plan.usage);
			std::atomic<bool> stopMedia(false);
			const int total = (int)jobs.size();

			runInBackground(
			    jobs.size(), workers, [&](size_t k)
			    {
			    const MediaJob& job = jobs[k];
			    size_t mi = mediaIndex(job.type);

			    // The user cancelled or the type was turned off: leave the rest for the next run.
			    if (sCancel)
			    {
				    stopMedia = true;
				    return;
			    }

			    if (!config.fetchesFromLibrary(job.type)) // turned off meanwhile
				    return;

			    if (projected >= plan.admit)
				    return; // the actual sizes ran past the estimates: the rest waits for the next sync

			    int n = ++done;
			    if (n == 1 || n % 10 == 0 || n == total)
				    setStatus(_("DOWNLOADING MEDIA") + " " + std::to_string(n) + "/" + std::to_string(total));

			    // Resources are static files; documents uploaded to RomM come from the content endpoint
			    const std::string& url = job.record->mediaUrl[mi];
			    std::string path = Utils::String::startsWith(url, "/api/") ? url : coverPath(url);

			    RommClient worker(config);
			    std::string dest = getMediaCacheDir(baseUrl, job.type) + "/" + job.record->mediaFile[mi];
			    HttpResult res = worker.download(path, dest, nullptr, &sCancel);

			    if (res.ok())
			    {
				    fetched++;
				    projected += Utils::FileSystem::getFileSize(dest);
			    }
			    else if (!res.cancelled && ++failures >= 20 && fetched == 0)
			    {
				    LOG(LogWarning) << "RomM: media downloads stopped, 20 failures and none downloaded";
				    stopMedia = true;
			    } },
			    stopMedia);

			if (fetched > 0)
			{
				sPendingChanges = true;   // shown once the game lists are reloaded
				notify(_("ROMM MEDIA DOWNLOADED") + " (" + std::to_string(fetched.load()) + ")");
			}
		}
	}
}   // namespace Romm
