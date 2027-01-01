// Compares the dialog layouts, the small shared UI rules, the scraper, NetPlay, decoration,
// collection and pad helpers in Rust with the C++ logic they replaced. Built with -DES_TESTS=ON,
// run with ctest.

#include "es_rust_collections_page.h"
#include "es_rust_netplay.h"
#include "es_rust_netplay_page.h"
#include "es_rust_pad_layout.h"
#include "es_rust_scraper.h"
#include "es_rust_scraper_search.h"
#include "es_rust_splash.h"
#include "es_rust_text.h"
#include "es_rust_ui_final_guards.h"
#include "es_rust_ui_layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <tuple>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20270104);

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 30)
			std::printf("FAILED %s\n", what.c_str());
	}

	bool close(float a, float b)
	{
		return std::fabs(a - b) <= 1e-5f * std::max(1.0f, std::fabs(a));
	}

	EsText view(const std::string& value)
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

	void collectBytes(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::vector<std::string>*>(out)->emplace_back(reinterpret_cast<const char*>(data), length);
	}

	struct SetInfo
	{
		std::string name;
		std::string path;
		std::string imageUrl;
	};

	std::string randomText(int maxLength = 12)
	{
		static const std::string chars = "abcXYZ 0123:._-\xC3\xA9\x80\xFF";
		std::string value;
		for (int length = below(maxLength + 1); length > 0; --length)
			value += chars[static_cast<size_t>(below(static_cast<int>(chars.size())))];
		return value;
	}

	std::string oldLower(std::string value)
	{
		const size_t length = es_text_lower(reinterpret_cast<uint8_t*>(value.data()), value.size());
		value.resize(length);
		return value;
	}

	struct Placement
	{
		float width;
		float height;
		float x;
		float y;
	};

	Placement oldMenuPlacement(float sw, float sh, float w, float h, bool full)
	{
		if (full)
			return { w, h, (sw - w) / 2, (sh - h) / 2 };
		return { w, h, (sw - w) / 2, sh * 0.15f };
	}

	Placement oldWidePlacement(float sw, float sh, float heightRatio, bool full)
	{
		if (full)
			return { sw, sh, 0, 0 };
		const float width = std::min(sh * 1.125f, sw * 0.90f);
		const float height = sh * heightRatio;
		return { width, height, (sw - width) / 2, (sh - height) / 2 };
	}

	void comparePlacements(const Placement& expected, const EsUiPlacement& found, const std::string& what)
	{
		check(close(expected.width, found.width) && close(expected.height, found.height) && close(expected.x, found.x) && close(expected.y, found.y), what);
	}

	void testDialogPlacements()
	{
		const bool flags[2] = { false, true };
		for (int round = 0; round < 400; ++round)
		{
			const float sw = static_cast<float>(320 + below(3500));
			const float sh = static_cast<float>(200 + below(1900));
			const float w = static_cast<float>(50 + below(static_cast<int>(sw)));
			const float h = static_cast<float>(50 + below(static_cast<int>(sh)));
			for (const bool full : flags)
			{
				comparePlacements(oldMenuPlacement(sw, sh, w, h, full), es_ui_menu_placement(sw, sh, w, h, full), "menu placement");
				const Placement expected = full ? Placement{ w, h, (sw - w) / 2, (sh - h) / 2 } : Placement{ w, h, (sw - w) / 2, sh * 0.5f };
				const EsUiSlide slide = es_ui_menu_slide(sw, sh, w, h, full);
				check(close(expected.x, slide.fromX) && close(expected.y, slide.fromY), "menu slide from");
				const Placement to = oldMenuPlacement(sw, sh, w, h, full);
				check(close(to.x, slide.toX) && close(to.y, slide.toY), "menu slide to");

				const float ratio = (below(2) == 0) ? 0.875f : 0.90f;
				comparePlacements(oldWidePlacement(sw, sh, ratio, full), es_ui_wide_dialog_placement(sw, sh, ratio, full), "wide placement");
				check(close(std::min(sh * 1.125f, sw * 0.90f), es_ui_wide_dialog_width(sw, sh)), "wide width");

				const EsUiFileBrowserLayout browser = es_ui_file_browser_layout(sw, sh, w, full);
				if (full)
					check(close(browser.width, sw) && close(browser.height, sh) && !browser.setPosition, "file browser full");
				else
				{
					const float height = sh * 0.875f;
					check(close(browser.width, w) && close(browser.height, height) && close(browser.x, (sw - w) / 2) && close(browser.y, (sh - height) / 2) && browser.setPosition,
					    "file browser");
				}

				Placement expectedMeta;
				if (full)
					expectedMeta = { sw, sh, 0, 0 };
				else
				{
					const float width = static_cast<float>(std::min(static_cast<int>(sh), static_cast<int>(sw * 0.90f)));
					const float height = sh * 0.82f;
					expectedMeta = { width, height, (sw - width) / 2, (sh - height) / 2 };
				}
				comparePlacements(expectedMeta, es_ui_meta_data_placement(sw, sh, full), "metadata placement");
			}
		}
	}

	void testTextRowsAndEcoMode()
	{
		std::string shown, edited, sized;
		es_ui_input_text_shown({ nullptr, 0 }, true, &shown, appendTo);
		check(shown.empty(), "empty password shown");
		shown.clear();
		es_ui_input_text_shown(view("secret"), true, &shown, appendTo);
		check(shown == "*********", "password shown");
		shown.clear();
		es_ui_input_text_shown(view("secret"), false, &shown, appendTo);
		check(shown == "secret", "plain text shown");
		edited.clear();
		es_ui_input_text_edited(view(""), true, &edited, appendTo);
		check(edited == "*********", "empty password edited");
		edited.clear();
		es_ui_input_text_edited(view("new"), false, &edited, appendTo);
		check(edited == "new", "plain text edited");
		es_ui_input_text_sized(view("value"), &sized, appendTo);
		check(sized == "value  ", "sized text");

		for (int round = 0; round < 300; ++round)
		{
			const std::string value = randomText();
			for (const bool password : { false, true })
			{
				const std::string oldShown = (password && !value.empty()) ? "*********" : value;
				const std::string oldEdited = password ? "*********" : value;
				shown.clear();
				edited.clear();
				sized.clear();
				es_ui_input_text_shown(view(value), password, &shown, appendTo);
				es_ui_input_text_edited(view(value), password, &edited, appendTo);
				es_ui_input_text_sized(view(oldShown), &sized, appendTo);
				check(shown == oldShown && edited == oldEdited && sized == oldShown + "  ", "text row");
			}
		}
		for (const bool isEco : { false, true })
		{
			const EsUiEcoMode eco = es_ui_eco_mode(isEco);
			check(eco.fpsLimit == (isEco ? 30 : 0) && eco.videoPreviews == !isEco, "eco mode");
		}
	}

	void testNetworkSentinel()
	{
		const std::vector<std::string> values = { "NOT CONNECTED", "", "192.168.1.2", "not connected", "NOT CONNECTED ", std::string("NOT\0CONNECTED", 13) };
		for (int round = 0; round < 300; ++round)
		{
			const std::string value = below(2) == 0 ? values[static_cast<size_t>(below(static_cast<int>(values.size())))] : randomText();
			check(es_network_connected(view(value)) == (value != "NOT CONNECTED"), "network sentinel");
		}
	}

	void testScraperSearchLayout()
	{
		const EsScraperSearchGrid grid = es_scraper_search_grid();
		check(grid.columns[0] == 0.0f && grid.columns[1] == 0.02f && grid.columns[2] == 0.24f && grid.columns[3] == 0.24f && grid.columns[4] == 0.02f, "grid columns");
		check(grid.rows[0] == 0.05f && grid.rows[1] == 0.50f && grid.rows[2] == 0.05f && grid.rows[3] == 0.0f && grid.rows[4] == 0.05f, "grid rows");
		check(grid.boxartCellScale == 0.9f, "boxart scale");

		for (int round = 0; round < 300; ++round)
		{
			const float col = static_cast<float>(10 + below(2000));
			const float row = static_cast<float>(10 + below(2000));
			const EsScraperSearchSize size = es_scraper_search_thumbnail_max_size(col, row);
			check(close(size.width, col * 0.9f) && close(size.height, row), "thumbnail size");
			const bool rtl = yes();
			const EsScraperSearchCell thumbnail = es_scraper_search_thumbnail_cell(rtl);
			check(thumbnail.x == (rtl ? 3 : 2) && thumbnail.y == 1, "thumbnail cell");
			const EsScraperSearchCell metadata = es_scraper_search_metadata_cell(rtl);
			check(metadata.x == (rtl ? 2 : 3) && metadata.y == 1, "metadata cell");
			const int32_t rowIndex = below(12) * 2;
			const EsScraperSearchPairCells pair = es_scraper_search_metadata_pair_cells(rtl, rowIndex);
			check(pair.label.x == (rtl ? 1 : 0) && pair.value.x == (rtl ? 0 : 1) && pair.label.y == rowIndex && pair.value.y == rowIndex, "metadata pair cells");

			const float gridHeight = static_cast<float>(below(15)) * 0.5f;
			const size_t pairCount = 6;
			check(es_scraper_search_metadata_needed(gridHeight, pairCount) == (gridHeight > static_cast<float>(pairCount)), "metadata needed");
			const float gridWidth = static_cast<float>(100 + below(2000));
			const float maxLabel = static_cast<float>(below(300));
			const float letter = static_cast<float>(10 + below(40));
			const float font = static_cast<float>(10 + below(50));
			const EsScraperSearchMetadataLayout layout = es_scraper_search_metadata_layout(gridWidth, gridHeight + 1.0f, maxLabel, letter, font);
			check(close(layout.rowHeightPerc, (letter + 2) / (gridHeight + 1.0f)), "metadata row height");
			check(close(layout.labelWidthPerc, (maxLabel * 1.2f) / gridWidth), "metadata label width");
			check(close(layout.ratingHeight, font * 0.65f), "metadata rating height");
		}

		const EsScraperSearchFixedEntries fixed = es_scraper_search_fixed_entries();
		check(fixed.leftSpacer.x == 1 && fixed.leftSpacer.y == 0 && fixed.leftSpacer.width == 1 && fixed.leftSpacer.height == 6 && !fixed.leftSpacer.canFocus &&
		        !fixed.leftSpacer.resize && fixed.leftSpacer.borders == 1,
		    "left spacer");
		check(fixed.topSpace.x == 2 && fixed.topSpace.y == 0 && fixed.topSpace.width == 3 && fixed.topSpace.borders == 1, "top space");
		check(fixed.resultList.x == 0 && fixed.resultList.y == 0 && fixed.resultList.width == 1 && fixed.resultList.height == 5 && fixed.resultList.canFocus &&
		        fixed.resultList.resize && fixed.resultList.borders == (2 | 1 | 8),
		    "result list");
		check(fixed.resultDesc.x == 2 && fixed.resultDesc.y == 3 && fixed.resultDesc.width == 2 && fixed.resultDesc.height == 1 && !fixed.resultDesc.canFocus &&
		        fixed.resultDesc.resize && fixed.resultDesc.borders == 0,
		    "result desc");
		check(fixed.bottomSpace.x == 1 && fixed.bottomSpace.y == 4 && fixed.bottomSpace.width == 4 && fixed.bottomSpace.borders == 2, "bottom space");
	}

	struct ScrapeHost
	{
		bool gameList = false;
		bool hasSystem = false;
		std::string system = "nes";
		bool group = false;
		uint8_t cursor = 0;
		std::string cursorName = "megadrive";
		int calls = 0;
	};

	EsScraperCursorSystem scrapeCursorSystem(void* context, void* out, EsAppend append);

	struct ScrapeHostCallbacks
	{
		ScrapeHost* host;
	};

	bool scrapeGameList(void* context)
	{
		auto* host = static_cast<ScrapeHostCallbacks*>(context)->host;
		host->calls++;
		return host->gameList;
	}

	bool scrapeSystemName(void* context, void* out, EsAppend append)
	{
		auto* host = static_cast<ScrapeHostCallbacks*>(context)->host;
		host->calls++;
		if (!host->hasSystem)
			return false;
		append(out, reinterpret_cast<const uint8_t*>(host->system.data()), host->system.size());
		return true;
	}

	bool scrapeGroupSystem(void* context)
	{
		auto* host = static_cast<ScrapeHostCallbacks*>(context)->host;
		host->calls++;
		return host->group;
	}

	EsScraperCursorSystem scrapeCursorSystem(void* context, void* out, EsAppend append)
	{
		auto* host = static_cast<ScrapeHostCallbacks*>(context)->host;
		host->calls++;
		if (host->cursor == 0)
			return EsScraperCursorSystem::NoCursor;
		if (host->cursor == 1)
			return EsScraperCursorSystem::NoSystem;
		append(out, reinterpret_cast<const uint8_t*>(host->cursorName.data()), host->cursorName.size());
		return EsScraperCursorSystem::Named;
	}

	void testScraperPage()
	{
		for (int round = 0; round < 300; ++round)
		{
			const std::string value = randomText();
			const std::string image = randomText();
			EsScraperBoxChoice expected = EsScraperBoxChoice::Add;
			if (value.empty())
				expected = EsScraperBoxChoice::Ignore;
			else if (value == image)
				expected = EsScraperBoxChoice::Remove;
			check(es_scraper_box_choice(view(value), view(image)) == expected, "box choice");
		}

		for (int round = 0; round < 300; ++round)
		{
			const uint32_t medias = generator();
			const uint32_t feature = static_cast<uint32_t>(below(32));
			const std::string key = randomText(6);
			const std::string scraper = randomText(6);
			const bool isSite = yes(), isMedia = yes();
			bool expected = false;
			if (isSite)
				expected = scraper == key;
			else if (isMedia)
				expected = (medias & (1U << feature)) != 0;
			check(es_scraper_need_available(isSite, isMedia, view(key), feature, view(scraper), medias) == expected, "scraper need");
		}
		check(!es_scraper_need_available(false, true, view(""), 32, view(""), 0xFFFFFFFFu), "media bit beyond the mask");
		check(!es_scraper_need_available(false, false, view("Steam"), 1, view("Steam"), 0xFFFFFFFFu), "other need");

		for (int round = 0; round < 300; ++round)
		{
			const bool game = yes(), collection = yes(), ignore = yes(), supported = yes();
			int called = 0;
			bool result = es_scraper_system_scrapable(game, collection, ignore, &called, [](void* context)
			    {
				    (*static_cast<int*>(context))++;
				    return true; });
			check(result == (game && !collection && !ignore), "scrapable result");
			if (game && !collection && !ignore)
				check(called == 1, "scrapable asked");
			else
				check(called == 0, "scrapable skipped");
			int calledUnsupported = 0;
			const bool supportedResult = es_scraper_system_scrapable(game, collection, ignore, &calledUnsupported, [](void* context)
			    {
				    (*static_cast<int*>(context))++;
				    return false; });
			check(!supportedResult, "scrapable unsupported");
			check(calledUnsupported == ((game && !collection && !ignore) ? 1 : 0), "scrapable unsupported asked");
			(void)supported;
		}

		for (int round = 0; round < 400; ++round)
		{
			ScrapeHost host;
			host.gameList = yes();
			host.hasSystem = yes();
			host.group = yes();
			host.cursor = static_cast<uint8_t>(below(3));
			host.cursorName = randomText(8);
			host.system = randomText(8);
			ScrapeHostCallbacks context = { &host };
			const EsScraperSystemHost callbacks = { &context, scrapeGameList, scrapeSystemName, scrapeGroupSystem, scrapeCursorSystem };

			bool expectedHas = false;
			std::string expected;
			if (host.gameList && host.hasSystem)
			{
				expectedHas = true;
				expected = host.system;
				if (host.group)
				{
					if (host.cursor == 0)
						expected = host.system;
					else if (host.cursor == 1)
						expectedHas = false;
					else
						expected = host.cursorName;
				}
			}
			std::string found;
			const bool has = es_scraper_current_system(&callbacks, &found, appendTo);
			check(has == expectedHas && (!has || found == expected), "current system");
			const int expectedCalls =
			    1 + (host.gameList ? 1 : 0) + (host.gameList && host.hasSystem ? 1 : 0) + (host.gameList && host.hasSystem && host.group ? 1 : 0);
			check(host.calls == expectedCalls, "current system calls");
		}
	}

	std::string randomNetplayName()
	{
		static const std::vector<std::string> pieces = { "Snes9x 2010", "Mupen64Plus Next", "Genesis Plus GX", "snes9x_next", "\xC3\x89mu", "", " " };
		std::string value;
		for (int count = below(3); count > 0; --count)
			value += pieces[static_cast<size_t>(below(static_cast<int>(pieces.size())))];
		return value;
	}

	void testNetplay()
	{
		for (int round = 0; round < 300; ++round)
		{
			std::vector<std::string> names;
			std::vector<EsText> views;
			for (int count = below(5); count > 0; --count)
				names.push_back(randomNetplayName());
			for (const std::string& name : names)
				views.push_back(view(name));
			const std::string core = randomNetplayName();
			bool expected = false;
			for (const std::string& name : names)
				if (oldLower(name) == core)
					expected = true;
			check(es_netplay_has_core(view(core), { views.data(), views.size() }) == expected, "has core");

			const bool netplay = yes(), needsCore = yes(), has = yes();
			check(es_netplay_searchable_system(netplay, needsCore, has) == (netplay && (!needsCore || has)), "searchable system");

			const bool isLan = yes(), hasFile = yes(), fileHasCore = yes();
			const std::string crc = below(2) ? "" : randomText(4);
			const std::string fileCrc = randomText(4);
			const std::string lobbyCore = below(2) ? "" : randomText(4);
			const EsLobbyFound found = es_netplay_found(isLan, hasFile, view(crc), view(fileCrc), view(lobbyCore), fileHasCore);
			check(found.isLan == isLan && found.isHere == hasFile, "netplay found file");
			check(found.isSameFile == (hasFile && !crc.empty() && fileCrc == crc), "netplay found crc");
			check(found.hasCore == (hasFile && !lobbyCore.empty() && fileHasCore), "netplay found core");

			const std::string port = below(3) == 0 ? "" : std::to_string(below(65535));
			const std::string expectedPort = port.empty() ? "55435" : "";
			check(text(es_netplay_default_port(view(port))) == expectedPort, "netplay default port");

			const std::string lobbyName = randomText(8), fileName = randomText(8), systemName = randomText(5);
			const bool hasLocalFile = yes();
			std::string name;
			es_netplay_entry_name(view(lobbyName), hasLocalFile, view(fileName), view(systemName), &name, appendTo);
			check(name == (hasLocalFile ? fileName + " [" + systemName + "]" : lobbyName), "netplay entry name");

			const float textHeight = static_cast<float>(10 + below(50));
			const float substringHeight = static_cast<float>(10 + below(50));
			const float detailsHeight = static_cast<float>(10 + below(50));
			const bool hasLock = yes();
			const float rowHeight = textHeight * 1.1f + substringHeight + detailsHeight;
			const float imageColWidth = rowHeight * 1.15f;
			const EsNetplayEntryLayout layout = es_netplay_entry_layout(textHeight, substringHeight, detailsHeight, hasLock);
			check(close(layout.rowHeight, rowHeight) && close(layout.imageColWidth, imageColWidth) && layout.imageOrigin == 0.5f && layout.imagePadding == 4.0f,
			    "netplay entry layout");
			check(layout.col1Percent == 0.015f && layout.col3Percent == (hasLock ? 0.055f : 0.002f) && layout.row0 == textHeight && layout.row1 == substringHeight &&
			        layout.row2 == detailsHeight,
			    "netplay entry columns");
		}
	}

	void collectSet(void* out, EsText name, EsText path, EsText image)
	{
		auto* sets = static_cast<std::vector<SetInfo>*>(out);
		sets->push_back({ text(name), text(path), text(image) });
	}

	void testDecorations()
	{
		namespace fs = std::filesystem;
		const fs::path root = fs::temp_directory_path() / ("es-ui-layout-parity-" + std::to_string(generator()));
		const fs::path user = root / "user";
		const fs::path system = root / "system";
		fs::create_directories(user / "mine");
		fs::create_directories(user / "default" / "systems");
		fs::create_directories(user / "default_extra");
		fs::create_directories(user / ".hidden");
		fs::create_directories(system / "other");
		fs::create_directories(system / "default");
		std::ofstream(user / "file").put('x');
		std::ofstream(user / "default" / "systems" / "nes.png").put('x');
		std::ofstream(user / "default_extra" / "default.png").put('x');
		std::ofstream(user / "mine" / "default.png").put('x');
		std::ofstream(system / "other" / "default.png").put('x');

		const std::vector<std::string> roots = { user.string(), system.string() };
		std::vector<EsText> textViews;
		for (const std::string& path : roots)
			textViews.push_back(view(path));
		for (const std::string& systemName : { std::string("nes"), std::string("snes"), std::string("") })
		{
			for (const bool cache : { false, true })
			{
				std::vector<SetInfo> found;
				es_decoration_sets({ textViews.data(), textViews.size() }, view(systemName), cache, &found, collectSet);

				std::vector<SetInfo> expected;
				for (const std::string& rootPath : roots)
				{
					if (!fs::is_directory(rootPath))
						continue;
					std::vector<std::string> entries;
					for (const auto& entry : fs::directory_iterator(rootPath))
					{
						const std::string name = entry.path().filename().string();
						if (!name.empty() && name[0] == '.')
							continue;
						if (!entry.is_directory())
							continue;
						entries.push_back(entry.path().string());
					}
					for (const std::string& folder : entries)
					{
						SetInfo info;
						info.name = folder.substr(rootPath.size() + 1);
						info.path = folder;
						if (info.name.rfind("default", 0) == 0)
						{
							const std::string image = rootPath + "/" + info.name + "/systems/" + systemName + ".png";
							if (fs::exists(image))
								info.imageUrl = image;
						}
						if (info.imageUrl.empty())
						{
							const std::string image = folder + "/default.png";
							if (fs::exists(image))
								info.imageUrl = image;
						}
						expected.push_back(info);
					}
				}
				auto sortSets = [](std::vector<SetInfo>& sets)
				{
					std::sort(sets.begin(), sets.end(), [](const auto& a, const auto& b)
					    { return std::tie(a.name, a.path, a.imageUrl) < std::tie(b.name, b.path, b.imageUrl); });
				};
				sortSets(found);
				sortSets(expected);
				check(found.size() == expected.size(), "decoration set count");
				for (size_t i = 0; i < std::min(found.size(), expected.size()); ++i)
					check(found[i].name == expected[i].name && found[i].path == expected[i].path && found[i].imageUrl == expected[i].imageUrl, "decoration set");
			}
		}
		std::error_code error;
		fs::remove_all(root, error);
	}

	void testCollections()
	{
		for (int round = 0; round < 400; ++round)
		{
			const bool populated = yes(), children = yes(), arcade = yes();
			check(es_collections_has_games(populated, children, arcade) == (populated ? children : arcade), "collection has games");

			std::vector<uint8_t> flags;
			std::vector<bool> bools;
			for (int count = below(10); count > 0; --count)
			{
				const bool flag = yes();
				flags.push_back(flag ? 1 : 0);
				bools.push_back(flag);
			}
			std::vector<size_t> expected;
			for (int pass = 0; pass < 2; ++pass)
				for (size_t i = 0; i < bools.size(); ++i)
					if (bools[i] == (pass == 1))
						expected.push_back(i);
			std::vector<size_t> found;
			es_collections_custom_order(flags.data(), flags.size(), &found, [](void* out, size_t place)
			    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
			check(found == expected, "custom collections order");

			std::vector<std::string> names;
			std::vector<EsText> views;
			for (int count = below(10); count > 0; --count)
			{
				std::string name = randomText(8);
				names.push_back(name);
			}
			for (const std::string& name : names)
				views.push_back(view(name));
			std::vector<std::string> sortedNames = names;
			std::ranges::sort(sortedNames);
			std::vector<std::string> foundNames;
			es_collections_sorted_groups({ views.data(), views.size() }, &foundNames, collectBytes);
			check(foundNames == sortedNames, "sorted groups");

			const std::string name = randomText(8);
			std::string key;
			es_collections_ungroup_key(view(name), &key, appendTo);
			check(key == name + ".ungroup", "ungroup key");
		}
	}

	void addCodes(void* out, const int32_t* codes, size_t count)
	{
		auto* lists = static_cast<std::vector<std::vector<int>>*>(out);
		if (count == 0)
			lists->emplace_back();
		else
			lists->emplace_back(codes, codes + count);
	}

	struct RefBinding
	{
		bool kept;
		int id;
	};

	RefBinding oldConvert(int kind, int id, const std::vector<std::vector<int>>& lists, bool toUdev)
	{
		auto indexOf = [](const std::vector<int>& codes, int code)
		{
			const auto it = std::find(codes.begin(), codes.end(), code);
			return it == codes.end() ? -1 : static_cast<int>(it - codes.begin());
		};
		if (kind == 3)
			return { true, id };
		if (kind == 0 || kind == 1)
		{
			const auto& from = kind == 0 ? (toUdev ? lists[0] : lists[1]) : (toUdev ? lists[2] : lists[3]);
			const auto& to = kind == 0 ? (toUdev ? lists[1] : lists[0]) : (toUdev ? lists[3] : lists[2]);
			if (id < 0 || id >= static_cast<int>(from.size()))
				return { false, 0 };
			const int index = indexOf(to, from[static_cast<size_t>(id)]);
			return { index >= 0, index };
		}
		if (kind == 2)
		{
			static const std::vector<int> udevHats = { 0, 1, 2, 3 };
			const auto& from = toUdev ? lists[4] : udevHats;
			const auto& to = toUdev ? udevHats : lists[4];
			if (id < 0 || id >= static_cast<int>(from.size()))
				return { false, 0 };
			const int index = indexOf(to, from[static_cast<size_t>(id)]);
			return { index >= 0, index };
		}
		return { false, 0 };
	}

	bool oldDigitalHats(EsText value)
	{
		if (value.length == 0)
			return true;
		const char* c = reinterpret_cast<const char*>(value.data);
		if (c[0] == 0)
			return true;
		return std::strcmp(c, "0") != 0 && std::strcmp(c, "false") != 0;
	}

	void testPads()
	{
		const std::vector<int32_t> keys = { 0x130, 0x131, 0x120, 30, 105 };
		const EsPadAxis axes[] = { { 0x10, -1, 1, 0, 0, 0 }, { 0x11, -1, 1, 0, 0, 0 }, { 1, 0, 255, 0, 0, 0 }, { 0x28, 0, 255, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } };
		std::vector<std::vector<int>> lists;
		es_pad_layout({ keys.data(), keys.size() }, { axes, 5 }, false, &lists, addCodes);
		check(lists.size() == 5, "pad layout lists");
		if (lists.size() != 5)
			return;
		const std::vector<int>& sdlButtons = lists[0];
		const std::vector<int>& udevButtons = lists[1];
		const std::vector<int>& sdlAxes = lists[2];
		const std::vector<int>& udevAxes = lists[3];
		const std::vector<int>& sdlHats = lists[4];
		const EsPadNumbering numbering = { { sdlButtons.data(), sdlButtons.size() }, { udevButtons.data(), udevButtons.size() },
			{ sdlAxes.data(), sdlAxes.size() }, { udevAxes.data(), udevAxes.size() }, { sdlHats.data(), sdlHats.size() } };

		bool oldSame = sdlButtons == udevButtons && sdlAxes == udevAxes;
		for (size_t i = 0; i < sdlHats.size(); ++i)
			if (sdlHats[i] != static_cast<int>(i))
				oldSame = false;
		check(es_pad_same_numbering(&numbering) == oldSame, "pad same numbering");

		for (int kind = 0; kind < 4; ++kind)
			for (int id = -2; id < 10; ++id)
				for (const bool toUdev : { false, true })
				{
					const RefBinding expected = oldConvert(kind, id, lists, toUdev);
					const EsPadConversion converted = es_pad_convert_binding(static_cast<uint8_t>(kind), id, &numbering, toUdev);
					check(converted.kept == expected.kept && (!converted.kept || converted.id == expected.id), "pad convert binding");
				}

		const std::vector<std::string> hatValues = { "", "0", "1", "false", "true", "0x", "false ", "FALSE" };
		for (const std::string& value : hatValues)
		{
			const EsText textValue = view(value);
			check(es_pad_digital_hats(textValue) == oldDigitalHats(textValue), "pad digital hats");
		}
		EsText nullValue = { nullptr, 0 };
		check(es_pad_digital_hats(nullValue) == oldDigitalHats(nullValue), "pad digital hats null");
		const std::string withZero("0\0x", 3);
		const EsText zeroValue = view(withZero);
		check(es_pad_digital_hats(zeroValue) == oldDigitalHats(zeroValue), "pad digital hats embedded zero");

		const std::vector<std::string> paths = { "", "/dev/input/event0", "/dev/input/", "/dev/input", "/dev/inputx", "/etc/passwd" };
		for (const std::string& path : paths)
		{
			const bool oldValid = !path.empty() && path.starts_with("/dev/input/");
			check(es_pad_device_path_ok(view(path)) == oldValid, "pad device path");
		}
		const std::vector<std::string> emulators = { "libretro", "retroarch", "dolphin", "RetroArch", "" };
		for (const std::string& emulator : emulators)
			check(es_pad_uses_udev(view(emulator)) == (emulator == "libretro" || emulator == "retroarch"), "pad uses udev");
	}

	void testZOrder()
	{
		for (int round = 0; round < 400; ++round)
		{
			const size_t count = static_cast<size_t>(below(20));
			std::vector<float> z(count);
			for (float& value : z)
			{
				const int pick = below(6);
				value = pick == 0 ? 0.0f : pick == 1 ? 5.0f
				    : pick == 2                      ? -0.0f
				    : pick == 3                      ? static_cast<float>(below(10))
				    : pick == 4                      ? 10.0f
				                                     : -static_cast<float>(below(10));
			}
			std::vector<size_t> expected(count);
			for (size_t i = 0; i < count; ++i)
				expected[i] = i;
			std::stable_sort(expected.begin(), expected.end(), [&](size_t a, size_t b)
			    { return z[b] > z[a]; });
			std::vector<size_t> found(count);
			es_splash_sort_extras(z.data(), count, found.data());
			check(found == expected, "z order");
		}
	}
}   // namespace

int main()
{
	testDialogPlacements();
	testTextRowsAndEcoMode();
	testNetworkSentinel();
	testScraperSearchLayout();
	testScraperPage();
	testNetplay();
	testDecorations();
	testCollections();
	testPads();
	testZOrder();
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
