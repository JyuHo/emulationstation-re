// The C++ code that es-utils/src/romm_media_cache.rs replaced.
#include "reference/OldMediaCache.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <utility>

namespace OldRomm
{
	constexpr unsigned long long MB = 1024ULL * 1024ULL;
	constexpr unsigned long long GB = 1024ULL * MB;

	enum class Media { Cover = 0, Manual, Walkthrough, Marquee, Bezel, Video,
		Box, BoxBack, Box3d, FanArt, TitleShot, Wheel, Mix, Cartridge,
		MixV2, Screenshot, BoxSide, CoverLarge, Count };

struct MediaItem
{
	const EsRommMedia* record = nullptr;
	Media type = Media::Cover;
	bool cached = false;
	unsigned long long size = 0;   // actual when cached, estimated otherwise
	bool pinned = false;
	long long viewed = 0;
	int tier = 0;
};

	int mediaTier(Media type, int image)
	{
		if (static_cast<int>(type) == image || type == Media::Cover)
			return 6;

		switch (type)
		{
		case Media::Marquee:
		case Media::Wheel:
		case Media::Box:
			return 5;
		case Media::BoxBack:
		case Media::BoxSide:
		case Media::Box3d:
		case Media::TitleShot:
		case Media::Cartridge:
		case Media::Screenshot:
			return 4;
		case Media::FanArt:
		case Media::Mix:
		case Media::MixV2:
		case Media::CoverLarge:
		case Media::Bezel:
			return 3;
		case Media::Manual:
		case Media::Walkthrough:
			return 2;
		case Media::Video:
			return 1;
		default:
			return 3;
		}
	}

	// Rough sizes of what is not cached yet (refined by the average of the cached files of the type)
	unsigned long long defaultSize(Media type)
	{
		switch (type)
		{
		case Media::Video:
			return 10 * MB;
		case Media::Manual:
			return 8 * MB;
		case Media::Walkthrough:
			return 3 * MB;
		case Media::Bezel:
		case Media::FanArt:
		case Media::CoverLarge:
			return 600 * 1024;
		case Media::Mix:
		case Media::MixV2:
		case Media::Box3d:
			return 500 * 1024;
		case Media::Marquee:
		case Media::Wheel:
		case Media::BoxSide:
			return 100 * 1024;
		default:
			return 250 * 1024;
		}
	}

	bool ranksAbove(const MediaItem& a, const MediaItem& b)
	{
		if (a.pinned != b.pinned)
			return a.pinned;
		if (a.tier != b.tier)
			return a.tier > b.tier;
		if (a.viewed != b.viewed)
			return a.viewed > b.viewed;
		if (a.record->game != b.record->game)
			return a.record->game < b.record->game;
		return (int)a.type < (int)b.type;
	}

	int mediaTier(int kind, int image)
	{
		return mediaTier(static_cast<Media>(kind), image);
	}

	unsigned long long mediaCacheLimit(const std::string& cacheSize, const EsRommDisk* disk, unsigned long long usageNow)
	{
	const bool known = disk != nullptr;
	const unsigned long long total = known ? disk->total : 0;
	const unsigned long long available = known ? disk->available : 0;

	unsigned long long limit;
	if (cacheSize == "unlimited")
		limit = ~0ULL;
	else if (cacheSize == "auto" || cacheSize.empty() || atoll(cacheSize.c_str()) <= 0)
		limit = known ? std::min(total / 10, 10 * GB) : 2 * GB;
	else
		limit = (unsigned long long)atoll(cacheSize.c_str()) * MB;

	if (!known)
		return limit;

	// Free space for ROM downloads comes first
	unsigned long long keepFree = std::min(5 * GB, total / 10);
	unsigned long long room = available > keepFree ? available - keepFree : 0;
	return std::min(limit, usageNow + room);
}

	MediaPlan planMediaCache(const std::vector<EsRommMedia>& medias, const std::vector<EsRommCachedMedia>& files, int image, const std::string& setting, const EsRommDisk* disk)
	{
		MediaPlan plan;
		std::map<Media, std::map<std::string, unsigned long long>> cached;
		std::map<std::pair<int, std::string>, size_t> places;
		std::map<Media, unsigned long long> typeBytes, typeCount;

		for (size_t i = 0; i < files.size(); ++i)
		{
			const Media type = static_cast<Media>(files[i].kind);
			const std::string file = Utils::RustText::text(files[i].name);
			cached[type][file] = files[i].size;
			places[{ files[i].kind, file }] = i;
			plan.usage += files[i].size;
			typeBytes[type] += files[i].size;
			typeCount[type]++;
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

		for (const EsRommMedia& media : medias)
		{
			const Media type = static_cast<Media>(media.kind);
			const std::string file = Utils::RustText::text(media.name);
			MediaItem item;
			item.record = &media;
			item.type = type;
			item.pinned = media.isPinned;
			item.viewed = media.viewed;
			item.tier = mediaTier(type, image);

			auto c = cached[type].find(file);
			item.cached = c != cached[type].cend();
			long long known = media.size;
			if (item.cached)
				item.size = c->second;
			else
				item.size = known > 0 ? (unsigned long long)known : estimate(type);

			wanted[type].insert(file);
			items.push_back(item);
		}

		// Files no game wants any more (type not selected, game gone, downloaded, hidden): evicted
		for (auto& type : cached)
		{
			for (auto& file : type.second)
			{
				if (wanted[type.first].count(file.first) == 0)
				{
					plan.evict.push_back(places[{ static_cast<int>(type.first), file.first }]);
					plan.usage -= std::min(plan.usage, file.second);
				}
			}
		}

		std::sort(items.begin(), items.end(), ranksAbove);

		plan.limit = mediaCacheLimit(setting, disk, plan.usage);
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
			plan.evict.push_back(places[{ victim->record->kind, Utils::RustText::text(victim->record->name) }]);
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

			plan.download.push_back(item.record - medias.data());
			projected += item.size;
		}

		return plan;
	}
}   // namespace OldRomm
