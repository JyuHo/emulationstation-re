// The old C++ scraper capabilities and name resolution, copied from the files and tag named below.
// Plain values replace Settings and the scraper objects.

#include "reference/OldScraperKind.h"

namespace OldScraperKind
{
	// Scraper::ScraperMediaSource values of v4.0.0 (991edc886), es-app/src/scrapers/Scraper.h
	enum
	{
		Screenshot = 1,
		Video = 2,
		Marquee = 3,
		Box2d = 4,
		Box3d = 5,
		FanArt = 6,
		TitleShot = 7,
		Cartridge = 8,
		Map = 9,
		Manual = 10,
		Wheel = 11,
		Mix = 12,
		BoxBack = 13,
		Magazine = 14,
		PadToKey = 15,
		Ratings = 16,
		Bezel_16_9 = 17,
		ShortTitle = 18,
		Region = 19,
		WheelHD = 20,
	};

	// getSupportedMedias() of each scraper at tag v4.0.0 (991edc886):
	// 0 ScreenScraperScraper.cpp, 1 GamesDBJSONScraper.cpp, 2 HfsDBPlatforms.cpp,
	// 3 IGDBScraper.cpp, 4 ArcadeDBJSONScraper.cpp, 5 SteamScraper.cpp, 6 SteamGridDBScraper.cpp.
	std::set<int> supportedMedias(int kind)
	{
		switch (kind)
		{
		case 0:
		{
			static std::set<int> mdds = {
				Screenshot, Box2d, Box3d, Marquee, TitleShot, Video, FanArt, Map, BoxBack, TitleShot,
				Wheel, WheelHD, Marquee, Mix, Manual, Ratings, PadToKey, Bezel_16_9, Region
			};
			return mdds;
		}
		case 1:
		{
			static std::set<int> mdds = { Screenshot, Box2d, Wheel, FanArt, TitleShot };
			return mdds;
		}
		case 2:
		{
			static std::set<int> mdds = {
				Screenshot, Box2d, Box3d, Marquee, Wheel, TitleShot, Video, FanArt, Manual, BoxBack
			};
			return mdds;
		}
		case 3:
		{
			static std::set<int> mdds = { Screenshot, Box2d, FanArt };
			return mdds;
		}
		case 4:
		{
			static std::set<int> mdds = { Screenshot, Box2d, Marquee, TitleShot, Video, ShortTitle };
			return mdds;
		}
		case 5:
		{
			static std::set<int> mdds = { Screenshot, Box2d, Wheel, FanArt, Video, Ratings };
			return mdds;
		}
		case 6:
		{
			static std::set<int> medias = { Box2d, Wheel, FanArt };
			return medias;
		}
		default:
			return {};
		}
	}

	// es-app/src/scrapers/ScraperMediaSupported.cpp at tag v4.0.0 (991edc886), Scraper::isMediaSupported
	bool isMediaSupported(int kind, int media)
	{
		auto mdds = supportedMedias(kind);
		return mdds.find(media) != mdds.cend();
	}

	// es-app/src/scrapers/ScraperHasMedia.cpp at tag v4.0.0 (991edc886), Scraper::getMediaSet
	uint32_t mediaSet(int kind)
	{
		uint32_t result = 0;
		for (const auto media : supportedMedias(kind))
			result |= 1U << media;
		return result;
	}

	// es-app/src/scrapers/Scraper.cpp at tag v4.0.0 (991edc886), Scraper::getScraper
	std::string resolveName(const std::string& requested, const std::string& configured)
	{
		auto scraper = requested;
		if (scraper.empty())
			scraper = configured;
		return scraper;
	}
}   // namespace OldScraperKind
