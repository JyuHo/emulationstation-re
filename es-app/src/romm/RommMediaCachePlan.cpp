// Cache plan of one synchronization: what to download, best first, and what to evict, so that the
// cache stays under its limit with room for the next sync. The plan uses the ranking helpers and
// the viewed times, and only takes decisions; the caller performs the transfers and removals.
#include "romm/RommMediaCache.h"
#include "romm/RommMediaCacheInternal.h"

#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "utils/FileSystemUtil.h"

#include <algorithm>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Romm
{
	// ---------------------------------------------------------------------------------------------
	// Plan
	// ---------------------------------------------------------------------------------------------

	MediaPlan planMediaCache(const RommConfig& config, const std::vector<const CatalogRecord*>& games, const std::set<int>& pinnedRoms)
	{
		MediaPlan plan;
		const std::string baseUrl = config.baseUrl();

		// What is in the cache now, per media type: file name -> size
		std::map<Media, std::map<std::string, unsigned long long>> cached;
		std::map<Media, unsigned long long> typeBytes, typeCount;

		for (auto& m : allMedia())
		{
			std::string dir = getMediaCacheDir(baseUrl, m.type);
			if (!Utils::FileSystem::isDirectory(dir))
				continue;

			for (const auto& file : Utils::FileSystem::getDirContent(dir, false, false))
			{
				unsigned long long size = Utils::FileSystem::getFileSize(file);
				cached[m.type][Utils::FileSystem::getFileName(file)] = size;
				plan.usage += size;
				typeBytes[m.type] += size;
				typeCount[m.type]++;
			}
		}

		auto estimate = [&](Media type)
		{
			if (typeCount[type] >= 5)
				return typeBytes[type] / typeCount[type];

			return defaultSize(type);
		};

		// Every media the cache could hold: the types fetched from the library, of these games
		std::vector<MediaItem> items;
		std::map<Media, std::set<std::string>> wanted;

		for (auto record : games)
		{
			bool pinned = pinnedRoms.count(record->romId) > 0;
			long long viewed = gameLastViewed(record->romId);

			for (auto& m : allMedia())
			{
				const std::string& file = record->mediaFile[mediaIndex(m.type)];
				if (file.empty() || !config.fetchesFromLibrary(m.type))
					continue;

				MediaItem item;
				item.record = record;
				item.type = m.type;
				item.pinned = pinned;
				item.viewed = viewed;
				item.tier = mediaTier(m.type, config);

				auto c = cached[m.type].find(file);
				item.cached = c != cached[m.type].cend();
				long long known = record->mediaSize[mediaIndex(m.type)];   // 0: older RomM, no size given
				if (item.cached)
					item.size = c->second;
				else
					item.size = known > 0 ? (unsigned long long)known : estimate(m.type);

				wanted[m.type].insert(file);
				items.push_back(item);
			}
		}

		// Files no game wants any more (type not selected, game gone, downloaded, hidden): evicted
		for (auto& type : cached)
		{
			for (auto& file : type.second)
			{
				if (wanted[type.first].count(file.first) == 0)
				{
					plan.evict.push_back(getMediaCacheDir(baseUrl, type.first) + "/" + file.first);
					plan.usage -= std::min(plan.usage, file.second);
				}
			}
		}

		std::sort(items.begin(), items.end(), ranksAbove);

		plan.limit = mediaCacheLimit(config, plan.usage);
		plan.admit = plan.limit == ~0ULL ? ~0ULL : plan.limit / 10 * 9;

		// Eviction queue: cached items, lowest rank first
		std::deque<const MediaItem*> lowest;
		for (auto it = items.rbegin(); it != items.rend(); ++it)
			if (it->cached)
				lowest.push_back(&*it);

		unsigned long long projected = plan.usage;
		auto evictLowest = [&]()
		{
			const MediaItem* victim = lowest.front();
			lowest.pop_front();
			plan.evict.push_back(getMediaCacheDir(baseUrl, victim->type) + "/" + victim->record->mediaFile[mediaIndex(victim->type)]);
			projected -= std::min(projected, victim->size);
		};

		// Over the limit (setting lowered, disk filling up): down to 90 %
		if (projected > plan.limit)
			while (projected > plan.admit && !lowest.empty())
				evictLowest();

		// Downloads, best first; a missing media may push out cached ones that rank below it, but only
		// when that makes enough room (never evict for something that will not fit anyway)
		for (auto& item : items)
		{
			if (item.cached)
				continue;

			if (projected + item.size > plan.admit)
			{
				unsigned long long freeable = 0;
				for (auto victim : lowest)
				{
					if (!ranksAbove(item, *victim))
						break;

					freeable += victim->size;
					if (projected - std::min(projected, freeable) + item.size <= plan.admit)
						break;
				}

				if (projected - std::min(projected, freeable) + item.size > plan.admit)
					continue;   // does not fit, even by pushing out what ranks below it

				while (projected + item.size > plan.admit)
					evictLowest();
			}

			plan.download.push_back(item);
			projected += item.size;
		}

		return plan;
	}
}   // namespace Romm
