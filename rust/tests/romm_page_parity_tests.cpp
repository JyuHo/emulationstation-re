// Compares the medias of RomM and the texts of its pages and of its downloads in Rust with the C++ code they replaced:
// RommMedia.cpp, GuiRommSettingsMedia.cpp, GuiRommSettingsLibrary.cpp and GuiRommDownload.cpp. Built with -DES_TESTS=ON, run
// with ctest.

#include "MetaData.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937_64 generator(20261227);   // always the same data, so a failure can be reproduced

	long long below(long long limit)
	{
		return static_cast<long long>(generator() % static_cast<unsigned long long>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	struct OldMedia
	{
		const char* name;
		const char* key;
		const char* label;
		MetaDataId metadata;
		const char* cacheDir;
		const char* legacyConf;
		const char* saveSuffix;
		bool imageOnly;
		bool canBeImage;
	};
	const OldMedia OLD_MEDIAS[] = {
		// clang-format off
		//  type                 key            label                 ES field               cache folder    legacy setting       save suffix   image only  can be image
		{ "Cover",       "cover",       "COVER",              MetaDataId::Image,     "covers",       "romm.covers",       "",           false,      true },
		{ "Manual",      "manual",      "MANUAL",             MetaDataId::Manual,    "manuals",      "romm.manuals",      "",           false,      false },
		{ "Walkthrough", "walkthrough", "WALKTHROUGH",        MetaDataId::Map,       "walkthroughs", "romm.walkthroughs", "",           false,      false },
		{ "Marquee",     "marquee",     "MARQUEE",            MetaDataId::Marquee,   "marquees",     "",                  "",           false,      true },
		{ "Bezel",       "bezel",       "BEZEL",              MetaDataId::Bezel,     "bezels",       "",                  "",           false,      false },
		{ "Video",       "video",       "VIDEO",              MetaDataId::Video,     "videos",       "",                  "",           false,      false },
		// ScreenScraper media stored by RomM (and media of gamelists imported into RomM),
		// in the ES fields the Batocera ScreenScraper scraper uses for them
		{ "Box",         "box",         "BOX (FRONT)",        MetaDataId::Thumbnail, "boxes",        "",                  "",           false,      true },
		{ "BoxBack",     "boxback",     "BOX (BACK)",         MetaDataId::BoxBack,   "boxbacks",     "",                  "",           false,      true },
		{ "Box3d",       "box3d",       "BOX (3D)",           MetaDataId::BoxArt,    "boxes3d",      "",                  "",           false,      true },
		{ "FanArt",      "fanart",      "FAN ART",            MetaDataId::FanArt,    "fanarts",      "",                  "",           false,      true },
		{ "TitleShot",   "titleshot",   "TITLE SCREEN",       MetaDataId::TitleShot, "titleshots",   "",                  "",           false,      true },
		{ "Wheel",       "wheel",       "WHEEL (LOGO)",       MetaDataId::Wheel,     "wheels",       "",                  "",           false,      true },
		// The ES scraper has no name for mix images (its default, <name>-image, is the cover's)
		{ "Mix",         "mix",         "MIX IMAGE",          MetaDataId::Mix,       "mixes",        "",                  "mix",        false,      true },
		{ "Cartridge",   "cartridge",   "CARTRIDGE / DISC",   MetaDataId::Cartridge, "cartridges",   "",                  "",           false,      true },
		{ "MixV2",       "mixv2",       "MIX IMAGE (V2)",     MetaDataId::Mix,       "mixes2",       "",                  "mixv2",      false,      true },
		// No ES field of their own: only as the image shown
		{ "Screenshot",  "screenshot",  "SCREENSHOT",         MetaDataId::Image,     "screenshots",  "",                  "screenshot", true,       true },
		{ "BoxSide",     "boxside",     "BOX (SIDE)",         MetaDataId::Image,     "boxsides",     "",                  "boxside",    true,       true },
		{ "CoverLarge",  "coverlarge",  "COVER (LARGE)",      MetaDataId::Image,     "coverslarge",  "",                  "",           true,       true },
		// clang-format on
	};

	void compareMedia(const EsRommMediaInfo& media, const OldMedia& old)
	{
		using Utils::RustText::text;
		const bool sameTexts = text(media.key) == old.key && text(media.label.text) == old.label && text(media.folder) == old.cacheDir && text(media.oldSetting) == old.legacyConf && text(media.suffix) == old.saveSuffix;
		check(sameTexts && media.field == old.metadata && media.isImageOnly == old.imageOnly && media.canBeImage == old.canBeImage, std::string("media ") + old.name);
	}

	void compareMedias()
	{
		size_t count = 0;
		es_romm_medias(&count, [](void* context, const EsRommMediaInfo* media)
		    {
			size_t& at = *static_cast<size_t*>(context);
			if (at < std::size(OLD_MEDIAS))
				compareMedia(*media, OLD_MEDIAS[at]);
			++at; });
		check(count == std::size(OLD_MEDIAS), "count of the medias");
	}

	std::string oldCacheSize(unsigned long long bytes)
	{
		char buf[32];
		if (bytes >= 1024ULL * 1024ULL * 1024ULL)
			snprintf(buf, sizeof(buf), "%.1f GB", bytes / (1024.0 * 1024.0 * 1024.0));
		else
			snprintf(buf, sizeof(buf), "%.0f MB", bytes / (1024.0 * 1024.0));
		return buf;
	}

	std::string oldSize(long long bytes)
	{
		char buf[32];
		if (bytes >= 1024LL * 1024LL * 1024LL)
			snprintf(buf, sizeof(buf), "%.2f GB", bytes / (1024.0 * 1024.0 * 1024.0));
		else
			snprintf(buf, sizeof(buf), "%.1f MB", bytes / (1024.0 * 1024.0));
		return buf;
	}

	std::string oldShortName(const std::string& name, size_t maxBytes)
	{
		if (name.size() <= maxBytes)
			return name;
		size_t cut = maxBytes - 3;
		while (cut > 0 && ((unsigned char)name[cut] & 0xC0) == 0x80)
			cut--;
		return name.substr(0, cut) + "...";
	}

	std::string oldProgress(const std::string& name, int percent, long long bytes, long long total)
	{
		if (total > 0)
			percent = (int)std::min(100LL, bytes * 100 / total);
		std::string text = "  " + std::to_string(percent < 0 ? 0 : percent) + "%\r\n" + name;
		if (bytes > 0 && total > 0)
			text += "  (" + oldSize(bytes) + " / " + oldSize(total) + ")";
		else if (bytes > 0)
			text += "  (" + oldSize(bytes) + ")";
		return text;
	}

	int oldCount(const std::string& text)
	{
		int count = 0;
		for (size_t pos = text.find("<rom "); pos != std::string::npos; pos = text.find("<rom ", pos + 5))
			count++;
		return count;
	}

	std::string randomText(const std::vector<std::string>& pieces, long long longest)
	{
		std::string text;
		for (long long left = below(longest); left > 0; --left)
			text += pieces[static_cast<size_t>(below(static_cast<long long>(pieces.size())))];
		return text;
	}

	long long randomSize()
	{
		return below(5) == 0 ? 0 : below(1LL << (1 + below(40)));
	}

	template <typename Function>
	std::string made(const Function& make)
	{
		std::string text;
		make(&text);
		return text;
	}
}   // namespace

int main()
{
	using Utils::RustText::append;
	using Utils::RustText::view;

	compareMedias();
	for (int i = 0; i < 200000; ++i)
	{
		const std::string name = randomText({ "a", "é", "漢", "🎮", " ", "Zelda" }, 40);
		const size_t longest = 3 + static_cast<size_t>(below(60));
		check(made([&](void* out)
		          { es_romm_short_name(view(name), longest, out, append); }) == oldShortName(name, longest),
		    "name " + name);

		const long long bytes = randomSize();
		const long long total = randomSize();
		const int percent = static_cast<int>(below(102)) - 1;
		check(made([&](void* out)
		          { es_romm_progress(view(name), percent, bytes, total, out, append); }) == oldProgress(name, percent, bytes, total),
		    "progress " + std::to_string(bytes) + " " + std::to_string(total));

		const bool hasLimit = below(3) != 0;
		check(made([&](void* out)
		          { es_romm_cache_use(bytes, hasLimit ? total : ~0ULL, out, append); }) == oldCacheSize(bytes) + (hasLimit ? " / " + oldCacheSize(total) : ""),
		    "cache " + std::to_string(bytes));

		const std::string library = randomText({ "<rom ", "<roms>", "<rom", " ", "<", "rom ", "/>" }, 30);
		check(static_cast<int>(es_romm_count_games(view(library))) == oldCount(library), "count " + library);
	}
	printf("%s (%d failures)\n", failures == 0 ? "OK" : "FAILED", failures);
	return failures == 0 ? 0 : 1;
}
