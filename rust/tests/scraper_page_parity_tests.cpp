// Compares the medias that the scraper looks for and its filters in Rust with the C++ code they replaced: ScraperHasMedia.cpp,
// ScraperMissingMedia.cpp and GuiScraperStartScrapePage.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "MetaData.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <map>
#include <random>
#include <set>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	enum ScraperMediaSource
	{
		Screenshot = 1,
		Video,
		Marquee,
		Box2d,
		Box3d,
		FanArt,
		TitleShot,
		Cartridge,
		Map,
		Manual,
		Wheel,
		Mix,
		BoxBack,
		Magazine,
		PadToKey,
		Ratings,
		Bezel_16_9,
		ShortTitle,
		Region,
		WheelHD
	};

	// The site, the settings and the game: what is not in the maps is off, or empty
	struct Asked
	{
		uint32_t medias = 0;
		std::map<std::string, std::string> settings;
		std::map<int, std::string> paths;
		std::set<std::string> files;

		bool isMediaSupported(ScraperMediaSource media) const { return (medias & (1U << media)) != 0; }
		bool isOn(const std::string& name) const { return settings.contains(name); }
		std::string text(const std::string& name) const { return isOn(name) ? settings.at(name) : ""; }
		std::string metadata(MetaDataId id) const { return paths.contains(id) ? paths.at(id) : ""; }
		bool exists(const std::string& path) const { return files.contains(path); }
		bool hasAnyMedia() const;
		bool hasMissingMedia() const;
	};

	bool Asked::hasAnyMedia() const
	{
		if (isMediaSupported(ScraperMediaSource::Screenshot) || isMediaSupported(ScraperMediaSource::Box2d) || isMediaSupported(ScraperMediaSource::Box3d) || isMediaSupported(ScraperMediaSource::Mix) || isMediaSupported(ScraperMediaSource::TitleShot) || isMediaSupported(ScraperMediaSource::FanArt))
			if (!text("ScrapperImageSrc").empty() && !metadata(MetaDataId::Image).empty() && exists(metadata(MetaDataId::Image)))
				return true;

		if (isMediaSupported(ScraperMediaSource::Box2d) || isMediaSupported(ScraperMediaSource::Box3d))
			if (!text("ScrapperThumbSrc").empty() && !metadata(MetaDataId::Thumbnail).empty() && exists(metadata(MetaDataId::Thumbnail)))
				return true;

		if (isMediaSupported(ScraperMediaSource::Wheel) || isMediaSupported(ScraperMediaSource::Marquee))
			if (!text("ScrapperLogoSrc").empty() && !metadata(MetaDataId::Marquee).empty() && exists(metadata(MetaDataId::Marquee)))
				return true;

		if (isMediaSupported(ScraperMediaSource::Manual))
			if (isOn("ScrapeManual") && !metadata(MetaDataId::Manual).empty() && exists(metadata(MetaDataId::Manual)))
				return true;

		if (isMediaSupported(ScraperMediaSource::Map))
			if (isOn("ScrapeMap") && !metadata(MetaDataId::Map).empty() && exists(metadata(MetaDataId::Map)))
				return true;

		if (isMediaSupported(ScraperMediaSource::FanArt))
			if (isOn("ScrapeFanart") && !metadata(MetaDataId::FanArt).empty() && exists(metadata(MetaDataId::FanArt)))
				return true;

		if (isMediaSupported(ScraperMediaSource::Video))
			if (isOn("ScrapeVideos") && !metadata(MetaDataId::Video).empty() && exists(metadata(MetaDataId::Video)))
				return true;

		if (isMediaSupported(ScraperMediaSource::BoxBack))
			if (isOn("ScrapeBoxBack") && !metadata(MetaDataId::BoxBack).empty() && exists(metadata(MetaDataId::BoxBack)))
				return true;

		if (isMediaSupported(ScraperMediaSource::TitleShot))
			if (isOn("ScrapeTitleShot") && !metadata(MetaDataId::TitleShot).empty() && exists(metadata(MetaDataId::TitleShot)))
				return true;

		if (isMediaSupported(ScraperMediaSource::Cartridge))
			if (isOn("ScrapeCartridge") && !metadata(MetaDataId::Cartridge).empty() && exists(metadata(MetaDataId::Cartridge)))
				return true;

		if (isMediaSupported(ScraperMediaSource::Bezel_16_9))
			if (isOn("ScrapeBezel") && !metadata(MetaDataId::Bezel).empty() && exists(metadata(MetaDataId::Bezel)))
				return true;

		return false;
	}

	bool Asked::hasMissingMedia() const
	{
		if (isMediaSupported(ScraperMediaSource::Screenshot) || isMediaSupported(ScraperMediaSource::Box2d) || isMediaSupported(ScraperMediaSource::Box3d) || isMediaSupported(ScraperMediaSource::Mix) || isMediaSupported(ScraperMediaSource::TitleShot) || isMediaSupported(ScraperMediaSource::FanArt))
			if (!text("ScrapperImageSrc").empty() && (metadata(MetaDataId::Image).empty() || !exists(metadata(MetaDataId::Image))))
				return true;

		if (isMediaSupported(ScraperMediaSource::Box2d) || isMediaSupported(ScraperMediaSource::Box3d))
			if (!text("ScrapperThumbSrc").empty() && (metadata(MetaDataId::Thumbnail).empty() || !exists(metadata(MetaDataId::Thumbnail))))
				return true;

		if (isMediaSupported(ScraperMediaSource::Wheel) || isMediaSupported(ScraperMediaSource::Marquee))
			if (!text("ScrapperLogoSrc").empty() && (metadata(MetaDataId::Marquee).empty() || !exists(metadata(MetaDataId::Marquee))))
				return true;

		if (isMediaSupported(ScraperMediaSource::Manual))
			if (isOn("ScrapeManual") && (metadata(MetaDataId::Manual).empty() || !exists(metadata(MetaDataId::Manual))))
				return true;

		if (isMediaSupported(ScraperMediaSource::Map))
			if (isOn("ScrapeMap") && (metadata(MetaDataId::Map).empty() || !exists(metadata(MetaDataId::Map))))
				return true;

		if (isMediaSupported(ScraperMediaSource::FanArt))
			if (isOn("ScrapeFanart") && (metadata(MetaDataId::FanArt).empty() || !exists(metadata(MetaDataId::FanArt))))
				return true;

		if (isMediaSupported(ScraperMediaSource::Video))
			if (isOn("ScrapeVideos") && (metadata(MetaDataId::Video).empty() || !exists(metadata(MetaDataId::Video))))
				return true;

		if (isMediaSupported(ScraperMediaSource::BoxBack))
			if (isOn("ScrapeBoxBack") && (metadata(MetaDataId::BoxBack).empty() || !exists(metadata(MetaDataId::BoxBack))))
				return true;

		if (isMediaSupported(ScraperMediaSource::TitleShot))
			if (isOn("ScrapeTitleShot") && (metadata(MetaDataId::TitleShot).empty() || !exists(metadata(MetaDataId::TitleShot))))
				return true;

		if (isMediaSupported(ScraperMediaSource::Cartridge))
			if (isOn("ScrapeCartridge") && (metadata(MetaDataId::Cartridge).empty() || !exists(metadata(MetaDataId::Cartridge))))
				return true;

		if (isMediaSupported(ScraperMediaSource::Bezel_16_9))
			if (isOn("ScrapeBezel") && (metadata(MetaDataId::Bezel).empty() || !exists(metadata(MetaDataId::Bezel))))
				return true;

		return false;
	}

	Asked anyGame()
	{
		static const std::string settings[] = { "ScrapperImageSrc", "ScrapperThumbSrc", "ScrapperLogoSrc", "ScrapeManual", "ScrapeMap", "ScrapeFanart", "ScrapeVideos", "ScrapeBoxBack", "ScrapeTitleShot", "ScrapeCartridge", "ScrapeBezel" };
		static const MetaDataId ids[] = { MetaDataId::Image, MetaDataId::Thumbnail, MetaDataId::Marquee, MetaDataId::Manual, MetaDataId::Map, MetaDataId::FanArt, MetaDataId::Video, MetaDataId::BoxBack, MetaDataId::TitleShot, MetaDataId::Cartridge, MetaDataId::Bezel };
		Asked asked;
		const int few = 1 + below(6);   // of the medias, so that the two answers are seen
		for (int media = Screenshot; media <= WheelHD; media++)
			asked.medias |= below(few) == 0 ? 1U << media : 0;
		for (const auto& name : settings)
			if (below(3) != 0)
				asked.settings[name] = "x";
		const int missing = 1 + below(5);
		for (const auto id : ids)
		{
			const std::string path = "/media/" + std::to_string(id);
			if (below(missing) == 0)
				asked.paths[id] = path;
			if (below(missing) == 0)
				asked.files.insert(path);
		}
		return asked;
	}

	bool isFound(const void* context, uint8_t id)
	{
		const Asked& asked = *static_cast<const Asked*>(context);
		const std::string path = asked.metadata(static_cast<MetaDataId>(id));
		return !path.empty() && asked.exists(path);
	}

	bool inRust(Asked& asked, bool isMissing)
	{
		const auto isWanted = [](void* context, EsText setting, bool isSource)
		{
			const Asked& asked = *static_cast<Asked*>(context);
			const std::string name = Utils::RustText::text(setting);
			return isSource ? !asked.text(name).empty() : asked.isOn(name);
		};
		const auto there = [](void* context, uint8_t id)
		{ return isFound(context, id); };
		const auto missing = [](void* context, uint8_t id)
		{ return !isFound(context, id); };
		return isMissing ? es_scraper_any_media(asked.medias, &asked, isWanted, missing) : es_scraper_any_media(asked.medias, &asked, isWanted, there);
	}

	// GuiScraperStart::loadScrapPage
	void checkFilters(int count)
	{
		static const int days[] = { 0, 1, 7, 15, 31, 90, 365 };
		struct Game
		{
			time_t date;
			bool isMissing;
			bool hasMedia;
		};
		for (int i = 0; i < count; i++)
		{
			const time_t now = 1800000000 + below(100000);
			const int around = days[below(7)] * 86400 + below(3) - 1;
			Game game = { below(8) == 0 ? 0 : now - around, below(2) == 0, below(2) == 0 };
			const EsScrapedGame scraped = {
				&game,
				[](void* game) -> int64_t
				{ return static_cast<Game*>(game)->date; },
				[](void* game)
				{ return static_cast<Game*>(game)->isMissing; },
				[](void* game)
				{ return static_cast<Game*>(game)->hasMedia; },
			};
			const int wanted = below(3);
			const int age = below(7);
			const bool isOld = age == 0 || game.date <= (now - (days[age] * 86400));
			const bool isWanted = wanted == 0 || (wanted == 1 ? game.isMissing : !game.hasMedia);
			check(es_scraper_takes(wanted, age, now, &scraped) == (isOld && isWanted), "filters " + std::to_string(wanted) + " " + std::to_string(age));
		}
		for (int kept = -3; kept < 12; kept++)
		{
			check(es_scraper_place(EsScraperList::Games, kept) == static_cast<size_t>(kept < 0 || kept > 2 ? 1 : kept), "games");
			check(es_scraper_place(EsScraperList::Ages, kept) == static_cast<size_t>(kept < 0 || kept > 6 ? 3 : kept), "ages");
		}
	}
}   // namespace

int main()
{
	int found = 0;
	int missing = 0;
	const int count = 200000;
	for (int i = 0; i < count; i++)
	{
		Asked asked = anyGame();
		const bool hasAny = asked.hasAnyMedia();
		const bool hasMissing = asked.hasMissingMedia();
		found += hasAny ? 1 : 0;
		missing += hasMissing ? 1 : 0;
		check(inRust(asked, false) == hasAny, "any media");
		check(inRust(asked, true) == hasMissing, "missing media");
	}
	check(found > count / 10 && found < count * 9 / 10 && missing > count / 10 && missing < count * 9 / 10, "both answers are seen");
	checkFilters(count);
	printf("%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
