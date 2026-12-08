#include "scrapers/GamesDBJSONHelpers.h"

#ifdef GAMESDB_APIKEY

namespace GamesDBJSON
{
	std::vector<std::string> getMediaTagNames(const std::string& imageSource)
	{
		if (imageSource == "ss" || imageSource == "mixrbv2" || imageSource == "mixrbv1" || imageSource == "mixrbv")
			return { "screenshot" };
		if (imageSource == "sstitle")
			return { "titlescreen" };
		if (imageSource == "box-2D" || imageSource == "box-3D")
			return { "boxart" };
		if (imageSource == "wheel" || imageSource == "marquee" || imageSource == "wheel-hd")
			return { "clearlogo" };

		return { imageSource };
	}

	std::string findMedia(const std::map<std::string, std::string>& map, const std::string& scrapeSource)
	{
		for (const std::string& key : getMediaTagNames(scrapeSource))
		{
			auto it = map.find(key);
			if (it != map.cend())
				return it->second;
		}

		return "";
	}
}   // namespace GamesDBJSON

#endif
