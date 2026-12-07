// Ranking of the cached media: the image shown and covers go first, then the artwork, then manuals
// and videos; a pinned game outranks any other, and the most recently viewed game breaks the ties.
#include "romm/RommMediaCache.h"

#include "romm/RommConfig.h"
#include "romm/RommMediaCacheInternal.h"

#include <string>

namespace Romm
{
	// ---------------------------------------------------------------------------------------------
	// Ranking
	// ---------------------------------------------------------------------------------------------

	int mediaTier(Media type, const RommConfig& config)
	{
		Media image;
		if ((config.imageMedia(image) && image == type) || type == Media::Cover)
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
		if (a.record->romId != b.record->romId)
			return a.record->romId < b.record->romId;
		return (int)a.type < (int)b.type;
	}
}   // namespace Romm
