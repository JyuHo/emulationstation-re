// Cache plan of one synchronization: what to download, best first, and what to evict, so that the
// cache stays under its limit with room for the next sync. The decisions are in Rust
// (rust/es-utils/src/romm_media_cache.rs); the caller performs the transfers and removals.
#include "es_rust.h"
#include "romm/RommMediaCache.h"
#include "romm/RommMediaCacheInternal.h"

#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <set>
#include <string>
#include <vector>

using Utils::RustText::view;

namespace Romm
{
	static_assert((int)Media::Count == 18, "the kinds of romm_media_cache.rs are in the same order");

	namespace
	{
		struct CachedFile
		{
			Media type;
			std::string path;
			std::string name;
			unsigned long long size;
		};

		std::vector<CachedFile> cachedFiles(const std::string& baseUrl)
		{
			std::vector<CachedFile> files;
			for (auto& m : allMedia())
			{
				const std::string dir = getMediaCacheDir(baseUrl, m.type);
				if (!Utils::FileSystem::isDirectory(dir))
					continue;

				for (const auto& file : Utils::FileSystem::getDirContent(dir, false, false))
					files.push_back({ m.type, file, Utils::FileSystem::getFileName(file), Utils::FileSystem::getFileSize(file) });
			}
			return files;
		}

		// Every media the cache could hold: the types fetched from the library, of these games
		void addMedias(const RommConfig& config, const CatalogRecord& record, bool pinned, std::vector<MediaItem>& items, std::vector<EsRommMedia>& medias)
		{
			const long long viewed = gameLastViewed(record.romId);
			for (auto& m : allMedia())
			{
				const std::string& file = record.mediaFile[mediaIndex(m.type)];
				if (file.empty() || !config.fetchesFromLibrary(m.type))
					continue;

				items.push_back({ &record, m.type });
				medias.push_back({ view(file), viewed, record.mediaSize[mediaIndex(m.type)], (int)m.type, record.romId, pinned });
			}
		}

		struct Result
		{
			const std::vector<MediaItem>& items;
			const std::vector<CachedFile>& files;
			MediaPlan plan;
		};

		void setPlan(void* out, const EsRommMediaPlan* from) noexcept
		{
			Result& result = *static_cast<Result*>(out);
			result.plan.usage = from->usage;
			result.plan.limit = from->limit;
			result.plan.admit = from->full;
			for (size_t i = 0; i < from->downloadCount; ++i)
				result.plan.download.push_back(result.items[from->downloads[i]]);
			for (size_t i = 0; i < from->removalCount; ++i)
				result.plan.evict.push_back(result.files[from->removals[i]].path);
		}
	}   // namespace

	MediaPlan planMediaCache(const RommConfig& config, const std::vector<const CatalogRecord*>& games, const std::set<int>& pinnedRoms)
	{
		const std::vector<CachedFile> files = cachedFiles(config.baseUrl());
		std::vector<EsRommCachedMedia> cached;
		for (const CachedFile& file : files)
			cached.push_back({ view(file.name), file.size, (int)file.type });

		std::vector<MediaItem> items;
		std::vector<EsRommMedia> medias;
		for (const CatalogRecord* record : games)
			addMedias(config, *record, pinnedRoms.count(record->romId) > 0, items, medias);

		const std::optional<EsRommDisk> disk = cacheDisk();
		Result result = { items, files, {} };
		es_romm_media_plan({ medias.data(), medias.size() }, { cached.data(), cached.size() }, shownImage(config), view(config.cacheSize), disk ? &*disk : nullptr, &result, setPlan);
		return result.plan;
	}
}   // namespace Romm
