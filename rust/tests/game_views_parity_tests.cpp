// Compares the views of the lists of games chosen in Rust (es_game_view_choose), their places, their transitions and
// their pictures with the C++ code they replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldGameViews.h"

#include "utils/RustText.h"

#include <cstdio>
#include <random>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	const std::string& pick(const std::vector<std::string>& list)
	{
		return list[generator() % list.size()];
	}

	void check(const std::string& what, const std::string& old, const std::string& now)
	{
		if (old != now && ++failures <= 10)
			printf("FAILED %s\n  old '%s'\n  new '%s'\n", what.c_str(), old.c_str(), now.c_str());
	}

	OldGameViews::File randomFile()
	{
		static const std::vector<std::string> videos = { "", "", "", "video" };
		OldGameViews::File file;
		file.image = generator() % 2 ? "image" : "";
		file.thumbnail = generator() % 2 ? "thumbnail" : "";
		file.marquee = generator() % 2 ? "marquee" : "";
		file.video = pick(videos);
		for (const MetaDataId id : { MetaDataId::TitleShot, MetaDataId::BoxArt, MetaDataId::FanArt, MetaDataId::Cartridge, MetaDataId::Mix, MetaDataId::BoxBack })
			file.others[id] = generator() % 3 == 0 ? "" : generator() % 2 ? "gone"
			                                                              : "other " + std::to_string(id);
		return file;
	}

	std::string describe(int type, const std::string& name, int grid)
	{
		return std::to_string(type) + " '" + name + "' " + std::to_string(grid);
	}

	// What ViewController does of the choice
	std::string chooseView(const OldGameViews::System& system, const OldGameViews::Settings& settings)
	{
		std::vector<EsGameView> views;
		for (const auto& [name, base] : system.theme->views)
			views.push_back({ view(name), view(base) });
		const EsGameViewWanted wanted = { view(settings.view), view(system.view), view(system.theme->byDefault) };
		const EsGameViewChoice choice = es_game_view_choose({ views.data(), views.size() }, &wanted);

		int type = choice.kind;
		const auto has = [&system](const std::string OldGameViews::File::* path)
		{
			return std::any_of(system.files.begin(), system.files.end(), [path](const OldGameViews::File* file)
			    { return !(file->*path).empty(); });
		};
		if (choice.looksForVideos && has(&OldGameViews::File::video))
			type = OldGameViews::VIDEO;
		else if (choice.looksForThumbnails && has(&OldGameViews::File::thumbnail))
			type = OldGameViews::DETAILED;

		return describe(type, text(choice.name), system.grid != 0 ? system.grid : choice.hasCommonGrid ? settings.grid
		                                                                                               : 0);
	}

	void testViews()
	{
		static const std::vector<std::string> names = { "basic", "detailed", "grid", "video", "gamecarousel", "Wall", "Rows", "Old" };
		static const std::vector<std::string> bases = { "basic", "detailed", "grid", "video", "gamecarousel", "", "unknown" };
		static const std::vector<std::string> wanted = { "", "automatic", "basic", "detailed", "grid", "video", "gamecarousel", "Wall", "Rows", "Old", "gone" };

		for (int i = 0; i < 300000; i++)
		{
			OldGameViews::System system;
			system.theme = std::make_shared<OldGameViews::Theme>();
			for (const std::string& name : names)
				if (generator() % 3)
					system.theme->views[name] = name[0] < 'a' ? pick(bases) : "";
			system.theme->byDefault = pick(wanted);
			system.view = generator() % 2 ? "" : pick(wanted);
			system.grid = generator() % 3 ? 0 : 7;

			std::vector<OldGameViews::File> files(generator() % 4);
			for (auto& file : files)
			{
				file = randomFile();
				system.files.push_back(&file);
			}

			const OldGameViews::Settings settings = { pick(wanted), generator() % 2 ? 0 : 5 };
			const OldGameViews::Choice old = OldGameViews::chooseView(&system, settings);
			check("view, " + settings.view + ", " + system.view + ", " + system.theme->byDefault, describe(old.type, old.name, old.grid), chooseView(system, settings));
		}
	}

	void testTransitions()
	{
		static const std::vector<std::string> names = { "", "auto", "fade", "slide", "fade & slide", "instant", "other" };
		for (const std::string& chosen : names)
			for (const std::string& byTheme : names)
				for (int i = 0; i < 4; i++)
				{
					const bool hasTheme = i & 1;
					const bool isInstant = i & 2;
					const EsViewTransition now = es_view_transition(view(chosen), view(hasTheme ? byTheme : ""), isInstant);
					check("transition " + chosen + ", " + byTheme, OldGameViews::transition(chosen, byTheme, hasTheme, isInstant), now == ES_VIEW_FADE ? "fade" : now == ES_VIEW_SLIDE ? "slide"
					                                                                                                                                                                   : "instant");
				}
	}

	void testPlaces()
	{
		for (int count = 1; count < 40; count++)
			for (int current = 0; current < count; current++)
			{
				const std::vector<int> old = OldGameViews::places(count, current);
				const int turn = es_game_lists_turn(current, count);
				std::string before, now;
				for (int i = 0; i < count; i++)
				{
					before += std::to_string(std::find(old.begin(), old.end(), i) - old.begin()) + " ";
					now += std::to_string((i + turn + count) % count) + " ";
				}
				check("places, " + std::to_string(current) + " of " + std::to_string(count), before, now);
			}
	}

	std::string picture(const OldGameViews::File& file, size_t source, bool isVideo)
	{
		uint8_t ids[3];
		const size_t count = es_game_pictures(source, isVideo, ids);
		for (size_t i = 0; i < count; i++)
		{
			const MetaDataId id = static_cast<MetaDataId>(ids[i]);
			std::string path = id == MetaDataId::Image ? file.image : id == MetaDataId::Thumbnail ? file.thumbnail
			    : id == MetaDataId::Marquee                                                       ? file.marquee
			                                                                                      : file.getMetadata(id);
			if (isVideo && !OldGameViews::exists(path))
				path.clear();
			if (!path.empty())
				return path;
		}
		return "";
	}

	void testPictures()
	{
		for (int i = 0; i < 50000; i++)
		{
			const OldGameViews::File file = randomFile();
			for (int source = OldGameViews::THUMBNAIL; source <= OldGameViews::MIX; source++)
			{
				const auto old = static_cast<OldGameViews::ImageSource>(source);
				check("tile " + std::to_string(source), OldGameViews::ofTile(&file, old), picture(file, source, false));
				check("video " + std::to_string(source), OldGameViews::beforeVideo(&file, old), picture(file, source, true));
			}
		}
	}

	void testPlayers()
	{
		for (const std::string value : { "", "0", "1", "2", "9", "10", "12", "1-4", "1-12", "4+", "1-4+", "-", "+", "-2", "x", "2 players", " 3", "1+2" })
		{
			std::string now;
			es_most_players(view(value), &now, Utils::RustText::append);
			check("players " + value, OldGameViews::players(value), now);
		}
	}
}   // namespace

int main()
{
	testViews();
	testTransitions();
	testPlaces();
	testPictures();
	testPlayers();
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
