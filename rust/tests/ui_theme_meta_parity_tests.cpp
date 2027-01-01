// Compares the remaining rules of the interface settings and of the metadata save in Rust with the C++ code they
// replaced: GuiMenuUI.cpp, GuiGamelistOptionsDestructor.cpp and GuiMetaDataEdSave.cpp. Built with -DES_TESTS=ON, run
// with ctest.

#include "MetaData.h"
#include "es_rust.h"
#include "es_rust_ui_theme_meta.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20270103);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 20)
			std::printf("FAILED %s\n", what.c_str());
	}

	EsText asText(const std::string& value)
	{
		return { reinterpret_cast<const uint8_t*>(value.data()), value.size() };
	}

	std::string text(EsText value)
	{
		if (value.length == 0)
			return "";
		return std::string(reinterpret_cast<const char*>(value.data), value.length);
	}

	void appendTo(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	void collectText(void* out, EsText value)
	{
		static_cast<std::vector<std::string>*>(out)->push_back(text(value));
	}

	std::string randomPieces(const std::vector<std::string>& pieces, int maxPieces)
	{
		std::string value;
		for (int count = below(maxPieces + 1); count > 0; --count)
			value += pieces[below(static_cast<int>(pieces.size()))];
		return value;
	}

	// Utils::String::toLower, as the old code called it.
	std::string oldLower(std::string value)
	{
		const size_t length = es_text_lower(reinterpret_cast<uint8_t*>(value.data()), value.size());
		value.resize(length);
		return value;
	}

	// Utils::String::startsWith: strncmp stops at the first zero byte.
	bool oldStartsWith(const std::string& value, const std::string& start)
	{
		return std::strncmp(value.c_str(), start.c_str(), start.size()) == 0;
	}

	std::vector<std::string> oldThemeOrder(std::vector<std::string> names)
	{
		std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b)
		    { return oldLower(a).compare(oldLower(b)) < 0; });
		return names;
	}

	std::vector<std::string> newThemeOrder(const std::vector<std::string>& names)
	{
		std::vector<EsText> views;
		views.reserve(names.size());
		for (const std::string& name : names)
			views.push_back(asText(name));
		std::vector<std::string> sorted;
		es_ui_theme_sort({ views.data(), views.size() }, &sorted, collectText);
		return sorted;
	}

	void testThemeSort()
	{
		const std::vector<std::vector<std::string>> fixed = {
			{},
			{ "Zelda", "alpha", "Beta", "gamma" },
			{ "theme", "Theme", "THEME", "a", "A", "b" },
			{ "Éclair", "écran", "Zèbre", "alpha", "\xC3\x89" },
			{ "a\0b", "A\0b", "a\0A", "\xFF", "\x80", "" },
		};
		for (const auto& names : fixed)
			check(newThemeOrder(names) == oldThemeOrder(names), "the order of fixed themes");

		static const std::vector<std::string> pieces = { "a", "A", "b", "B", "z", "Z", "theme", "Thème", "THÈME", "\xC3\x89", "\xC3\xA9", "\xFF", "\x80", "\0", " ", "-", "" };
		for (int round = 0; round < 400; ++round)
		{
			std::vector<std::string> names;
			for (int count = below(12); count > 0; --count)
				names.push_back(randomPieces(pieces, 5));
			const std::vector<std::string> got = newThemeOrder(names);
			const std::vector<std::string> expected = oldThemeOrder(names);
			check(got == expected, "the order of random themes");
			check(std::is_sorted(got.begin(), got.end(), [](const std::string& a, const std::string& b)
			          { return oldLower(a) < oldLower(b); }),
			    "the themes are sorted without regard to case");
		}
	}

	struct ResetCollector
	{
		std::vector<std::string> emptied;
		std::vector<size_t> views;
	};

	void resetEmpty(void* context, EsText name)
	{
		static_cast<ResetCollector*>(context)->emptied.push_back(text(name));
	}

	void resetView(void* context, size_t index)
	{
		static_cast<ResetCollector*>(context)->views.push_back(index);
	}

	// GuiMenuUI.cpp: the eight settings and "subset.*", then each system view.
	void oldResetThemeChange(const std::vector<std::string>& settings, size_t systemCount, ResetCollector& collector)
	{
		static const char* THEME_SETTINGS[] = { "ThemeRegionName", "ThemeColorSet", "ThemeIconSet", "ThemeMenu", "ThemeSystemView", "ThemeGamelistView", "GamelistViewStyle", "DefaultGridSize" };
		for (const char* name : THEME_SETTINGS)
			collector.emptied.push_back(name);
		for (const std::string& name : settings)
			if (oldStartsWith(name, "subset."))
				collector.emptied.push_back(name);
		for (size_t index = 0; index < systemCount; ++index)
			collector.views.push_back(index);
	}

	void testThemeReset()
	{
		static const std::vector<std::string> settingNames = { "GamelistViewStyle", "DefaultGridSize", "ThemeRegionName", "ThemeColorSet", "ThemeIconSet", "ThemeMenu",
			"ThemeSystemView", "ThemeGamelistView", "subset.a", "subset.", "subsetting.x", "subset.snes.logos", "Volume", "snes.ShowTags", "subset.\xFF\0x" };

		const auto checkOne = [](const std::vector<std::string>& settings, size_t systemCount, const std::string& where)
		{
			std::vector<EsText> views;
			views.reserve(settings.size());
			for (const std::string& name : settings)
				views.push_back(asText(name));

			ResetCollector got;
			es_ui_theme_change_reset({ views.data(), views.size() }, systemCount, &got, resetEmpty, resetView);
			ResetCollector expected;
			oldResetThemeChange(settings, systemCount, expected);

			std::vector<std::string> gotNames = got.emptied;
			std::vector<std::string> expectedNames = expected.emptied;
			std::sort(gotNames.begin(), gotNames.end());
			std::sort(expectedNames.begin(), expectedNames.end());
			check(gotNames == expectedNames, where + ": the settings emptied");
			check(got.views == expected.views, where + ": the views reset");
			check(!got.views.empty() == (systemCount != 0), where + ": the number of systems");
		};

		checkOne({}, 0, "no setting");
		checkOne({ "Volume", "subset.x" }, 3, "some settings");
		for (int round = 0; round < 300; ++round)
		{
			std::vector<std::string> settings;
			for (int count = below(12); count > 0; --count)
				settings.push_back(settingNames[below(static_cast<int>(settingNames.size()))]);
			checkOne(settings, static_cast<size_t>(below(5)), "random reset");
		}
	}

	// GuiGamelistOptionsDestructor.cpp: the prefix of the theme when the view mode changes.
	bool oldClearSubsets(const std::string& currentMode, const std::string& selectedMode, const std::string& themeFolder, const std::vector<std::string>& settings,
	    std::vector<std::string>& emptied)
	{
		if (currentMode != (selectedMode == "automatic" ? "" : selectedMode))
		{
			const std::string prefix = "subset." + themeFolder + ".";
			for (const std::string& name : settings)
				if (oldStartsWith(name, prefix))
					emptied.push_back(name);
			return true;
		}
		return false;
	}

	void clearEmpty(void* context, EsText name)
	{
		static_cast<std::vector<std::string>*>(context)->push_back(text(name));
	}

	void testClearSubsets()
	{
		static const std::vector<std::string> modes = { "", "automatic", "basic", "detailed", "grid", "video", "menu" };
		static const std::vector<std::string> folders = { "", "snes", "megadrive", "snes\0x", "\xFF" };
		static const std::vector<std::string> settingNames = { "subset.snes.a", "subset.snes.", "subset.snes2.a", "subset.nes.a", "subset.megadrive.x", "subset.\xFF.x",
			"subset.snes\0x.a", "subset.snes\0x", "subset.snes.a\0tail", "Volume", "subset.snes" };

		const auto checkOne = [](const std::string& currentMode, const std::string& selectedMode, const std::string& folder, const std::vector<std::string>& settings,
		                          const std::string& where)
		{
			std::vector<EsText> views;
			views.reserve(settings.size());
			for (const std::string& name : settings)
				views.push_back(asText(name));

			std::vector<std::string> got;
			const bool gotChanged = es_ui_gamelist_clear_subsets(asText(currentMode), asText(selectedMode), asText(folder), { views.data(), views.size() }, &got, clearEmpty);
			std::vector<std::string> expected;
			const bool expectedChanged = oldClearSubsets(currentMode, selectedMode, folder, settings, expected);
			check(gotChanged == expectedChanged, where + ": whether the view changed");
			check(got == expected, where + ": the settings emptied");
		};

		checkOne("", "automatic", "snes", { "subset.snes.a" }, "same view");
		checkOne("basic", "automatic", "snes", { "subset.snes.a" }, "changed view");
		for (int round = 0; round < 400; ++round)
		{
			const std::string current = modes[below(static_cast<int>(modes.size()))];
			const std::string selected = modes[below(static_cast<int>(modes.size()))];
			const std::string folder = folders[below(static_cast<int>(folders.size()))];
			std::vector<std::string> settings;
			for (int count = below(15); count > 0; --count)
				settings.push_back(settingNames[below(static_cast<int>(settingNames.size()))]);
			checkOne(current, selected, folder, settings, "random view change");
		}
	}

	const std::string HOME_FOLDER = "/home/me";

	void hostResolve(EsText path, EsText folder, void* out, EsAppend append)
	{
		std::string joined;
		const bool unfinished = es_path_resolve(path, folder, asText(HOME_FOLDER), &joined, appendTo);
		if (unfinished)
		{
			std::string normalized;
			es_path_normalize(asText(joined), &normalized, appendTo);
			append(out, reinterpret_cast<const uint8_t*>(normalized.data()), normalized.size());
		}
		else
			append(out, reinterpret_cast<const uint8_t*>(joined.data()), joined.size());
	}

	bool hostExists(EsText)
	{
		return true;
	}

	int64_t hostTime(EsText value)
	{
		const std::string string = text(value);
		if (string == "not-a-date-time" || string == "19700101T090000" || string.empty())
			return 0;
		int64_t time = 0;
		for (size_t index = 0; index < string.size() && index < 8; ++index)
			time = time * 10 + (string[index] - '0');
		return time;
	}

	void hostDate(int64_t, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(""), 0);
	}

	EsMetadataHost makeHost()
	{
		return { asText(HOME_FOLDER), hostResolve, hostExists, hostTime, hostDate };
	}

	std::string resolveString(const std::string& path, const std::string& folder)
	{
		std::string resolved;
		hostResolve(asText(path), asText(folder), &resolved, appendTo);
		return resolved;
	}

	std::string keptOld(size_t id, const std::string& shown, const EsMetadataHost& host)
	{
		std::string kept;
		es_metadata_kept(id, asText(shown), &host, &kept, appendTo);
		return kept;
	}

	struct TestRow
	{
		size_t id;
		std::string shown;
		std::string stored;
		std::string resolved;
	};

	std::vector<EsUiMetadataRow> rowViews(const std::vector<TestRow>& rows)
	{
		std::vector<EsUiMetadataRow> views;
		views.reserve(rows.size());
		for (const TestRow& row : rows)
			views.push_back({ row.id, asText(row.shown), asText(row.stored), asText(row.resolved) });
		return views;
	}

	// GuiMetaDataEdSave.cpp: the linked files outside the gamelist that the game does not have yet.
	std::set<std::string> oldOutside(const std::vector<TestRow>& rows, const std::string& root, const EsMetadataHost& host)
	{
		std::set<std::string> outside;
		for (const TestRow& row : rows)
		{
			if (!es_metadata_is_path(row.id))
				continue;
			const std::string value = keptOld(row.id, row.shown, host);
			if (value.empty())
				continue;
			const std::string path = resolveString(value, root);
			if (path != row.resolved && !oldStartsWith(path, root))
				outside.insert(value);
		}
		return outside;
	}

	void testOutsideFiles()
	{
		const EsMetadataHost host = makeHost();
		static const std::vector<size_t> ids = { MetaDataId::Image, MetaDataId::Video, MetaDataId::Marquee, MetaDataId::Manual, MetaDataId::Map, MetaDataId::ParentGame,
			MetaDataId::Name, MetaDataId::GenreIds, MetaDataId::Rating, MetaDataId::ReleaseDate, MetaDataId::LastPlayed, MetaDataId::Tags };
		static const std::vector<std::string> roots = { "", "/roms/snes", "/roms", "/roms/snes/", "/roms/snes2", "\xFF", "/roms/snes\0x" };
		static const std::vector<std::string> values = { "", ".", "./a.png", "./../x.png", "./sub/./a.png", "/roms/snes/a.png", "/roms/snes2/a.png", "/other/a.png", "~/a.png",
			"~/%FF/a.png", "a\0b", "\xFF", "not-a-date-time", "19700101T090000", "19950801T000000", " 5 ", ".\\win\\a.png" };

		const auto checkOne = [&](const std::vector<TestRow>& rows, const std::string& root, const std::string& where)
		{
			const std::vector<EsUiMetadataRow> views = rowViews(rows);
			std::vector<std::string> got;
			es_ui_metadata_outside_files(views.data(), views.size(), asText(root), &host, &got, collectText);
			const std::set<std::string> expectedSet = oldOutside(rows, root, host);
			const std::vector<std::string> expected(expectedSet.begin(), expectedSet.end());
			check(got == expected, where + ": the files outside the gamelist");
		};

		checkOne({}, "", "no row");
		checkOne({ { MetaDataId::Image, "./../other.png", "./old.png", "/roms/snes/old.png" } }, "/roms/snes", "one outside file");
		checkOne({ { MetaDataId::Image, "./good.png", "./old.png", "/roms/snes/good.png" } }, "/roms/snes", "one inside file");
		checkOne({ { MetaDataId::ReleaseDate, "./../x", "", "" } }, "/roms/snes", "not a path");

		for (int round = 0; round < 500; ++round)
		{
			const std::string root = roots[below(static_cast<int>(roots.size()))];
			std::vector<TestRow> rows;
			for (int count = below(12); count > 0; --count)
			{
				TestRow row;
				row.id = ids[below(static_cast<int>(ids.size()))];
				row.shown = values[below(static_cast<int>(values.size()))];
				row.stored = values[below(static_cast<int>(values.size()))];
				if (below(3) == 0)
					row.resolved = resolveString(row.shown, root);
				else if (below(2) == 0)
					row.resolved = row.stored;
				else
					row.resolved = values[below(static_cast<int>(values.size()))];
				rows.push_back(std::move(row));
			}
			checkOne(rows, root, "random outside files");
		}

		std::vector<std::string> none;
		es_ui_metadata_outside_files(nullptr, 0, asText(""), &host, &none, collectText);
		check(none.empty(), "no rows and a null pointer");
	}

	struct OldGenre
	{
		int id;
		int parentId;
		std::string nameEn;
	};

	const std::vector<OldGenre>& oldGenres()
	{
		static const std::vector<OldGenre> genres = {
			{ 1, 0, "Action" },
			{ 3, 1, "Race" },
			{ 2, 0, "Sport" },
			{ 4, 3, "Arcade" },
			{ 5, 99, "Orphan" },
			{ 6, 0, "" },
			{ 7, 7, "Self" },
			{ 8, 0, "First" },
			{ 8, 0, "Last" },
		};
		return genres;
	}

	std::map<int, OldGenre> oldGenreMap()
	{
		std::map<int, OldGenre> map;
		for (const OldGenre& genre : oldGenres())
			map[genre.id] = genre;
		return map;
	}

	std::vector<std::string> splitIds(const std::string& value)
	{
		std::vector<std::string> ids;
		es_text_split(asText(value), ',', true, &ids, [](void* out, const uint8_t* data, size_t length)
		    { static_cast<std::vector<std::string>*>(out)->emplace_back(reinterpret_cast<const char*>(data), length); });
		return ids;
	}

	std::string joinCommaSpace(const std::vector<std::string>& items)
	{
		std::string data;
		for (const std::string& item : items)
		{
			if (!data.empty())
				data += ", ";
			data += item;
		}
		return data;
	}

	// Genres::genreStringFromIds(ids, false), with the map of Genres::init.
	std::string oldGenreString(const std::map<int, OldGenre>& genres, const std::string& ids)
	{
		std::vector<std::string> names;
		for (const std::string& id : splitIds(ids))
		{
			const int number = es_text_to_integer(asText(id));
			const auto found = genres.find(number);
			if (found == genres.cend())
				continue;
			const auto parent = found->second.parentId != 0 ? genres.find(found->second.parentId) : genres.cend();
			if (parent != genres.cend())
				names.push_back(parent->second.nameEn + " / " + found->second.nameEn);
			else
				names.push_back(found->second.nameEn);
		}
		return joinCommaSpace(names);
	}

	std::string writeGenresFile()
	{
		const std::string path = (std::filesystem::temp_directory_path() / ("es-ui-theme-meta-genres-" + std::to_string(getpid()) + ".xml")).string();
		std::ostringstream xml;
		xml << "<genres>";
		for (const OldGenre& genre : oldGenres())
		{
			xml << "<genre><id>" << genre.id << "</id><nom_en>" << genre.nameEn << "</nom_en>";
			if (genre.parentId != 0)
				xml << "<parent>" << genre.parentId << "</parent>";
			xml << "</genre>";
		}
		xml << "</genres>";
		std::ofstream file(path, std::ios::binary);
		file << xml.str();
		return path;
	}

	void testGenreFromIds(EsGenres* genres)
	{
		const std::map<int, OldGenre> oldMap = oldGenreMap();
		static const std::vector<std::string> values = { "", "1", "1,3,2", "3,999,,3", " 1,1", "0,x,1abc", "6,1", "1,6", "7", "5", "8", "4,3,1", "1\0,2,3",
			"\xFF,2", ",,,", "-1,1", "+1", "3 , 2", "99" };

		for (const std::string& value : values)
		{
			std::string got;
			es_ui_genre_from_ids(genres, asText(value), &got, appendTo);
			check(got == oldGenreString(oldMap, value), "the genre names of " + value);
		}

		static const std::vector<std::string> pieces = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "99", ",", " ", "-", "+", "x", "\0", "\xFF", "" };
		for (int round = 0; round < 500; ++round)
		{
			const std::string value = randomPieces(pieces, 8);
			std::string got;
			es_ui_genre_from_ids(genres, asText(value), &got, appendTo);
			check(got == oldGenreString(oldMap, value), "random genre names for \"" + value + "\"");
		}

		std::string none;
		es_ui_genre_from_ids(nullptr, asText("1,3"), &none, appendTo);
		check(none.empty(), "no genres loaded");
	}

	std::string copyResult(size_t id, const std::string& path, const std::string&)
	{
		if (path.find("fail") != std::string::npos)
			return path;
		return "/copied/" + std::to_string(id) + "/" + path;
	}

	struct CopyRecord
	{
		size_t id;
		std::string path;
		std::string root;
		bool operator==(const CopyRecord&) const = default;
	};

	struct KeepSink
	{
		std::vector<std::pair<size_t, std::string>> sets;
		std::vector<CopyRecord> copies;
	};

	void keepSet(void* context, size_t id, EsText value)
	{
		static_cast<KeepSink*>(context)->sets.emplace_back(id, text(value));
	}

	void keepCopy(void* context, size_t id, EsText path, EsText root, void* out, EsAppend append)
	{
		const std::string pathString = text(path);
		const std::string rootString = text(root);
		auto* sink = static_cast<KeepSink*>(context);
		sink->copies.push_back({ id, pathString, rootString });
		const std::string result = copyResult(id, pathString, rootString);
		append(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	// GuiMetaDataEd::keep, before it called Rust.
	void oldKeep(const std::vector<TestRow>& rows, const std::string& root, const std::set<std::string>& filesToCopy, const EsMetadataHost& host,
	    const std::map<int, OldGenre>& genres, std::vector<std::pair<size_t, std::string>>& sets, std::vector<CopyRecord>& copies)
	{
		for (const TestRow& row : rows)
		{
			if (!es_metadata_is_changed(row.id, asText(row.stored), asText(row.shown), &host))
				continue;

			const std::string value = keptOld(row.id, row.shown, host);
			const bool isCopied = es_metadata_is_path(row.id) && filesToCopy.count(value) > 0;
			if (row.id == MetaDataId::GenreIds)
				sets.emplace_back(MetaDataId::Genre, oldGenreString(genres, value));
			if (isCopied)
			{
				copies.push_back({ row.id, value, root });
				sets.emplace_back(row.id, copyResult(row.id, value, root));
			}
			else
				sets.emplace_back(row.id, value);
		}
	}

	void testKeep(EsGenres* genres)
	{
		const EsMetadataHost host = makeHost();
		const std::map<int, OldGenre> oldMap = oldGenreMap();
		static const std::vector<size_t> ids = { MetaDataId::Image, MetaDataId::Video, MetaDataId::Manual, MetaDataId::ParentGame, MetaDataId::GenreIds, MetaDataId::Name,
			MetaDataId::SortName, MetaDataId::Rating, MetaDataId::ReleaseDate, MetaDataId::LastPlayed, MetaDataId::Favorite, MetaDataId::Tags, MetaDataId::Genre };
		static const std::vector<std::string> values = { "", ".", "./a.png", "./../outside.png", "./fail.png", "./\xFF\0.png", "/abs/a.png", "~/a.png", "copy", "0", "0.500000",
			"0.5", "19950801T000000", "19940801", "not-a-date-time", "19700101T090000", "3,1", "1,999", "true", "false", "a,b", "b,a", " ", " a " };
		static const std::vector<std::string> roots = { "", "/roms/snes", "/roms/snes/\xFF" };

		const auto checkOne = [&](const std::vector<TestRow>& rows, const std::string& root, const std::set<std::string>& filesToCopy, const std::string& where)
		{
			std::vector<std::string> copyFiles(filesToCopy.begin(), filesToCopy.end());
			std::vector<EsText> copyViews;
			copyViews.reserve(copyFiles.size());
			for (const std::string& file : copyFiles)
				copyViews.push_back(asText(file));

			const std::vector<EsUiMetadataRow> views = rowViews(rows);
			KeepSink got;
			es_ui_metadata_keep(views.data(), views.size(), asText(root), { copyViews.data(), copyViews.size() }, &host, genres, &got, keepSet, keepCopy);

			std::vector<std::pair<size_t, std::string>> expectedSets;
			std::vector<CopyRecord> expectedCopies;
			oldKeep(rows, root, filesToCopy, host, oldMap, expectedSets, expectedCopies);
			check(got.sets == expectedSets, where + ": the values written");
			check(got.copies == expectedCopies, where + ": the files copied");
		};

		checkOne({}, "", {}, "no row");
		checkOne({ { MetaDataId::Image, "./../outside.png", "./old.png", "/roms/snes/old.png" } }, "/roms/snes", { "./../outside.png" }, "one copied file");
		checkOne({ { MetaDataId::GenreIds, "3,1", "1", "1" } }, "/roms/snes", {}, "one genre list");

		for (int round = 0; round < 600; ++round)
		{
			const std::string root = roots[below(static_cast<int>(roots.size()))];
			std::vector<TestRow> rows;
			for (int count = below(12); count > 0; --count)
			{
				TestRow row;
				row.id = ids[below(static_cast<int>(ids.size()))];
				row.shown = values[below(static_cast<int>(values.size()))];
				row.stored = values[below(static_cast<int>(values.size()))];
				row.resolved = values[below(static_cast<int>(values.size()))];
				rows.push_back(std::move(row));
			}
			std::set<std::string> filesToCopy;
			for (int count = below(5); count > 0 && !rows.empty(); --count)
				filesToCopy.insert(rows[below(static_cast<int>(rows.size()))].shown);
			checkOne(rows, root, filesToCopy, "random keep");
		}

		KeepSink empty;
		es_ui_metadata_keep(nullptr, 0, asText(""), { nullptr, 0 }, &host, genres, &empty, keepSet, keepCopy);
		check(empty.sets.empty() && empty.copies.empty(), "no rows and null pointers");
	}
}   // namespace

int main()
{
	testThemeSort();
	testThemeReset();
	testClearSubsets();
	testOutsideFiles();

	const std::string genresPath = writeGenresFile();
	std::string error;
	EsGenres* genres = es_genres_open(asText(genresPath), nullptr, [](void*, const EsGenre*) {}, &error, appendTo);
	check(genres != nullptr && error.empty(), "genres opened");
	if (genres != nullptr)
	{
		testGenreFromIds(genres);
		testKeep(genres);
		es_genres_close(genres);
	}
	std::filesystem::remove(genresPath);

	if (failures != 0)
	{
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("OK: the same as the C++ code\n");
	return 0;
}
