// Compares the fields of the games kept in Rust, through MetaDataList, with the C++ code they replaced (reference/):
// reading and writing them in gamelist.xml, changing them, and what the scrapers give. Built with -DES_TESTS=ON, run
// with ctest.
//
// The games are made up. With gamelist.xml files as arguments, it also reads them, without changing them.

#include "reference/OldMetaData.h"

#include "GameVersions.h"
#include "MetaData.h"
#include "Paths.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/TimeUtil.h"
#include "utils/XmlDocument.h"

#include <chrono>
#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <vector>

// What the fields need from the rest of ES
namespace
{
	std::map<std::string, std::string> settings;
	int parentChanges = 0;
}   // namespace

bool Settings::_ClockMode12 = false;
bool Settings::_UseFileCache = false;
bool Settings::_PreloadMedias = false;
Settings::Settings() {}

Settings* Settings::getInstance()
{
	static Settings instance;
	return &instance;
}

std::string Settings::getString(const std::string& name)
{
	return settings[name];
}

bool Settings::getBool(const std::string& name)
{
	return settings[name] == "yes";
}

bool Settings::setBool(const std::string& name, bool value)
{
	settings[name] = value ? "yes" : "";
	return true;
}

Paths* Paths::_instance = nullptr;
Paths::Paths() {}

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

void GameVersions::invalidate()
{
	parentChanges++;
}

namespace
{
	using Old = OldMetaData::MetaDataList;
	using Utils::Xml::Document;
	using Utils::Xml::Node;

	int failures = 0;
	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(const std::string& old, const std::string& now, const std::string& what)
	{
		if (old != now && ++failures <= 10)
			printf("FAILED %s\n--- old\n%s\n--- new\n%s\n", what.c_str(), old.c_str(), now.c_str());
	}

	std::string savedXml(const auto& game, bool ignoreDefaults, const std::string& folder, bool fullPaths)
	{
		Document document;
		Node node = document.root().appendChild("game");
		game.appendToXML(node, ignoreDefaults, folder, fullPaths);

		std::string text;
		for (const auto& [name, value] : node.attributes())
			text += name + "=" + value + "\n";
		for (Node field = node.firstChild(); field; field = field.next())
		{
			text += field.name() + ":" + field.text();
			for (const auto& [name, value] : field.attributes())
				text += " " + name + "=" + value;
			text += "\n";
		}
		return text;
	}

	// All that ES can ask
	std::string described(const auto& game, time_t (*scraped)(const std::remove_cvref_t<decltype(game)>&, const std::string&))
	{
		std::string text = game.getName() + (game.wasChanged() ? " changed " : " same ") + std::to_string(game.getType()) + game.get("nothing") + "\n";
		for (int i = 0; i < MetaDataIdCount; i++)
		{
			const auto id = static_cast<MetaDataId>(i);
			text += std::to_string(i) + " " + game.get(id) + "|" + game.get(id, false) + "|" + std::to_string(game.getInt(id)) + "|" + std::to_string(game.getFloat(id)) + "\n";
		}
		for (const char* name : { "ScreenScraper", "TheGamesDB", "HfsDB", "ArcadeDB", "IGDB", "Steam", "SteamGridDB", "Other", "" })
			text += std::to_string(scraped(game, name)) + "\n";
		for (int way = 0; way < 4; way++)
			text += savedXml(game, way & 1, way == 3 ? "/roms" : "/roms/snes", way & 2);
		return text;
	}

	time_t oldScraped(const Old& game, const std::string& scraper)
	{
		const auto date = const_cast<Old&>(game).getScrapeDate(scraper);
		return date ? date->getTime() : 0;
	}

	time_t newScraped(const MetaDataList& game, const std::string& scraper)
	{
		return game.getScrapeDate(scraper);
	}

	void compare(const Old& old, const MetaDataList& now, const std::string& what)
	{
		check(described<Old>(old, oldScraped), described<MetaDataList>(now, newScraped), what);
	}

	struct Pair
	{
		Old old{ GAME_METADATA };
		MetaDataList now{ GAME_METADATA };

		void load(const Node& node, const OldMetaData::OldSystem& system, const std::string& what)
		{
			const bool isFolder = node.name() == "folder";
			const int before = parentChanges;
			const int oldBefore = OldMetaData::parentChanges;
			old.loadFromXML(isFolder ? FOLDER_METADATA : GAME_METADATA, node, &system);
			old.migrate(node);
			now.loadFromXML(isFolder ? FOLDER_METADATA : GAME_METADATA, node, system.folder);
			check(OldMetaData::parentChanges != oldBefore ? "new parent" : "", parentChanges != before ? "new parent" : "", "parent of " + what);
		}
	};

	const std::vector<std::string> VALUES = {
		"", " ", "a", " a ", "\ta", "a\n", " \n\t ", "true", "TRUE", "False", "0", "0.000000", "0.75", "-1", "-0.5", "1e2", "12abc", "not-a-date-time",
		"19940321T000000", "20241301T990000", "19700101T000000", "2024", "./a.png", "./missing.png", ".\\b\\c.png", ".", "./", "./../nes/a.png", "~/x.png", "~/../you/x.png",
		"/roms/snes/a.png", "/roms/snes", "/roms/snes/", "/roms/snes2/a.png", "/roms//snes/sub/../a.png", "/home/me/x.png", "/home/you/x.png", "/usr/share", ":/logo.png",
		"C:\\games\\a.png", "/etc/passwd", "/etc/hosts", "~", "\xC3\x89TOILE", "\xFF\xFE", "ZZZ(notgame)", "ZZZ(notgame) test", "a & b < c > \"d\""
	};

	const std::string& value()
	{
		return VALUES[below(VALUES.size())];
	}

	std::string key()
	{
		static const std::vector<std::string> others = { "path", "hash", "hash", "scrap", "scrap", "mine", "Name", "source", "" };
		if (below(4) == 0)
			return others[below(others.size() - 1)];
		return MetaDataList::getMDD()[below(MetaDataList::getMDD().size())].key;
	}

	void fill(Node node)
	{
		static const std::vector<std::string> scrapers = { "ScreenScraper", "TheGamesDB", "HfsDB", "ArcadeDB", "IGDB", "Steam", "SteamGridDB", "Other", "" };
		for (size_t i = below(14); i > 0; i--)
		{
			const std::string name = key();
			Node field = node.appendChild(name);
			if (name != "scrap")
				field.setText(value());
			else
			{
				if (below(8))
					field.addAttribute("name", scrapers[below(scrapers.size())]);
				if (below(8))
					field.addAttribute("date", below(3) ? "202" + std::to_string(below(7)) + "0615T121314" : value());
			}
		}
		for (size_t i = below(3); i > 0; i--)
			node.addAttribute(below(2) ? "id" : key(), value());
	}

	void setSettings()
	{
		for (const char* name : { "ScrapperImageSrc", "ScrapperThumbSrc", "ScrapperLogoSrc", "ScrapeVideos", "ScrapeFanart", "ScrapeBoxBack", "ScrapeTitleShot",
		         "ScrapeMap", "ScrapeManual", "ScrapeCartridge", "ScrapeNames", "ScrapeDescription", "ParseGamelistOnly" })
			settings[name] = below(2) ? "yes" : "";
		settings["Scraper"] = below(3) ? "ScreenScraper" : "TheGamesDB";
		Settings::setPreloadMedias(below(2));
	}

	void testFields()
	{
		const auto& old = Old::getMDD();
		const auto& now = MetaDataList::getMDD();
		check(std::to_string(old.size()), std::to_string(now.size()), "number of fields");
		for (size_t i = 0; i < old.size() && i < now.size(); i++)
		{
			const auto text = [](const MetaDataDecl& field)
			{
				return std::to_string(field.id) + field.key + std::to_string(field.type) + field.defaultValue + field.displayName + "|" + field.displayPrompt +
				       (field.isStatistic ? "s" : "") + (field.visibleForFolder ? "f" : "") + (field.isAttribute ? "a" : "");
			};
			check(text(old[i]), text(now[i]), "field " + std::to_string(i));
			const Pair game;
			check(std::to_string(game.old.getId(old[i].key)), std::to_string(game.now.getId(old[i].key)), "id of " + old[i].key);
			check(std::to_string(game.old.getType(old[i].id)), std::to_string(game.now.getType(old[i].id)), "type of " + old[i].key);
		}
	}

	void testGames(int count)
	{
		const std::vector<OldMetaData::OldSystem> systems = { { "/roms/snes" }, { "/etc" }, { "" }, { "/home/me/roms" } };
		Pair last;
		for (int i = 0; i < count; i++)
		{
			const std::string what = "game " + std::to_string(i);
			setSettings();
			Pair game;
			if (below(10))
			{
				Document document;
				Node node = document.root().appendChild(below(5) ? "game" : "folder");
				fill(node);
				game.load(node, systems[below(systems.size())], what);
				if (below(4) == 0)   // read again, as when a gamelist and its recovery files have the same game
					game.load(node, systems[below(systems.size())], what);
				compare(game.old, game.now, what + " read");
				if (below(2))
				{
					game.old.resetChangedFlag();
					game.now.resetChangedFlag();
				}
			}
			for (size_t change = below(8); change > 0; change--)
			{
				const std::string name = key();
				const std::string& text = value();
				game.old.set(name, text);
				game.now.set(name, text);
			}
			compare(game.old, game.now, what + " changed");

			Pair copy = game;
			copy.old.importScrappedMetadata(last.old);
			copy.now.importScrappedMetadata(last.now);
			compare(copy.old, copy.now, what + " scraped");
			compare(game.old, game.now, what + " after its copy");
			last = game;
		}
	}

	void testDates()
	{
		Pair game;
		game.old.setScrapeDate("Steam");
		game.now.setScrapeDate("Steam");
		compare(game.old, game.now, "scraper without dates");
		const time_t start = Utils::Time::now();
		game.now.setScrapeDate("HfsDB");
		check("ok", game.now.wasChanged() && game.now.getScrapeDate("HfsDB") >= start ? "ok" : "wrong", "new date");
	}

	void testFile(const std::string& path)
	{
		Document document;
		std::string error;
		document.read(path, error);
		const OldMetaData::OldSystem system{ Utils::FileSystem::getParent(path) };
		int count = 0;
		for (Node node = document.root().firstChild().firstChild(); node; node = node.next(), count++)
		{
			Pair game;
			game.load(node, system, path);
			compare(game.old, game.now, path + " " + node.child("path").text());
		}
		printf("%s: %d games\n", path.c_str(), count);
	}

	void measure()
	{
		using Clock = std::chrono::steady_clock;
		const OldMetaData::OldSystem system{ "/roms/snes" };
		Document document;
		Node list = document.root().appendChild("gameList");
		for (int i = 0; i < 2000; i++)
		{
			Node node = list.appendChild("game");
			for (const auto& field : MetaDataList::getMDD())
				if (field.id % 2 == 0 && !field.isAttribute)
					node.appendChild(field.key).setText(field.type == MD_PATH ? "./images/a game of this size.png" : "a text that is not short");
		}
		Settings::setPreloadMedias(false);
		const auto time = [](const char* what, auto work)
		{
			const auto start = Clock::now();
			for (int i = 0; i < 10; i++)
				work();
			printf("%s %.1f ms\n", what, std::chrono::duration<double, std::milli>(Clock::now() - start).count() / 10);
		};
		std::vector<Old> old(2000, Old(GAME_METADATA));
		std::vector<MetaDataList> now(2000, MetaDataList(GAME_METADATA));
		const auto each = [&list](auto work)
		{
			int i = 0;
			for (Node node = list.firstChild(); node; node = node.next())
				work(i++, node);
		};
		time("2000 games read, old", [&]
		    { each([&](int i, const Node& node)
			      { old[i] = Old(GAME_METADATA); old[i].loadFromXML(GAME_METADATA, node, &system); }); });
		time("2000 games read, new", [&]
		    { each([&](int i, const Node& node)
			      { now[i] = MetaDataList(GAME_METADATA); now[i].loadFromXML(GAME_METADATA, node, system.folder); }); });
		size_t size = 0;
		time("all fields, old", [&]
		    { for (const auto& game : old) for (int id = 0; id < MetaDataIdCount; id++) size += game.get(static_cast<MetaDataId>(id)).size(); });
		time("all fields, new", [&]
		    { for (const auto& game : now) for (int id = 0; id < MetaDataIdCount; id++) size -= game.get(static_cast<MetaDataId>(id)).size(); });
		check("0", std::to_string(size), "size of the values");
	}
}   // namespace

int main(int argc, char** argv)
{
	Old::initMetadata();
	MetaDataList::initMetadata();

	testFields();
	testDates();
	testGames(argc > 1 ? 0 : 6000);
	for (int i = 1; i < argc; i++)
		testFile(argv[i]);
	measure();

	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
