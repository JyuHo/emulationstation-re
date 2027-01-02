// Plays the same story with a made-up library: systems, folders, lists of games that are right or not, collections, filters,
// versions of a game, and a player who changes all of it. What it wrote with v4.0.0, from before the port of the library to
// Rust, is in reference/library-v4.0.0: record_library.sh writes it. scenario_parity_tests.cpp plays the stories again and
// compares.
//
// The reference comes from another computer: story_folders.cpp reads the folders in the order of the names, and each random
// choice has its own statement.

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Gamelist.h"
#include "GameVersions.h"
#include "Genres.h"
#include "Log.h"
#include "MetaData.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "Window.h"
#include "views/ViewController.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <stack>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

// Those of main.cpp, which is not in this program
std::string gPlayVideo;
int gPlayVideoDuration = 0;
bool gRenderDemo = false;
std::string gRenderDemoCapture;
bool enable_startup_game = true;

namespace
{
	using Texts = std::vector<std::string>;

	std::ofstream report;
	std::mt19937_64 generator;
	fs::path home;
	Window* window = nullptr;
	int fileCount = 0;

	// The folder of the story changes at each run
	std::string shown(std::string text)
	{
		const std::string folder = home.string();
		for (size_t at = text.find(folder); at != std::string::npos; at = text.find(folder, at))
			text.replace(at, folder.size(), "~");
		std::ranges::replace(text, '\n', ' ');
		return text;
	}

	void say(const std::string& text)
	{
		report << shown(text) << "\n";
		report.flush();
	}

	size_t below(size_t count)
	{
		return static_cast<size_t>(generator() % count);
	}

	bool oneIn(size_t count)
	{
		return below(count) == 0;
	}

	std::string pick(const Texts& list)
	{
		return list[below(list.size())];
	}

	std::string readFile(const fs::path& path)
	{
		std::ifstream stream(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(stream), {} };
	}

	void writeFile(const fs::path& path, const std::string& content)
	{
		std::error_code error;
		fs::create_directories(path.parent_path(), error);
		std::ofstream(path, std::ios::binary) << content;
	}

	std::string joined(Texts list, bool isSorted = true)
	{
		if (isSorted)
			std::ranges::sort(list);
		std::string text;
		for (const std::string& item : list)
			text += (text.empty() ? "" : ", ") + item;
		return text;
	}

	// ---- What is on the disk ----

	struct Folder
	{
		std::string name;
		std::string platforms;
		std::string extensions;
		std::string more;
		Texts files;
	};

	const std::string EMULATORS = "<emulators><emulator name=\"libretro\"><cores><core default=\"true\">snes9x</core><core netplay=\"true\">bsnes</core><core incompatible_extensions=\".zip .7z\">mesen</core></cores></emulator>"
	                              "<emulator name=\"alone\" command=\"alone %ROM%\" incompatible_extensions=\".sfc\"/></emulators>";

	const std::vector<Folder> FOLDERS = {
		{ "snes", "snes", ".sfc .zip .SMC", EMULATORS, { "Kart (Europe).sfc", "Kart (USA).sfc", "Zelda é & co.zip", "Action/Metal.sfc", "Action/Deep/Contra (Japan) (Rev 1).sfc", "Action/Deep/Alone.smc", "Sports/Golf.sfc", "notes.txt", ".hidden.sfc", "Kart-image.png", "images/Kart (USA).png", "images/Kart (Europe)-thumb.png", "images/Metal.jpg", "images/Golf-image.png", "images/Golf-marquee.jpg", "videos/Alone.mp4", "images/Metal-video.mp4", "Empty/readme.txt" } },
		{ "psx", "psx", ".cue .m3u .chd", "<emulators><emulator name=\"duckstation\"/></emulators>", { "Final (Disc 1).cue", "Final (Disc 1).bin", "Final (Disc 2).cue", "Final (Disc 2).bin", "Final.m3u", "Crash [!].cue", "Crash [!].bin", "rpg/Chrono.chd", "multi/One (Disc 1).cue", "multi/One.m3u" } },
		{ "mame", "arcade", ".zip", "", { "neogeo.zip", "1942.zip", "kof98.zip", "outrun.zip", "opwolf.zip", "galaga.zip", "pacman.zip" } },
		{ "fbneo", "arcade", ".zip", "<group>arcade</group>", { "kof98.zip", "sf2.zip", "sub/dkong.zip" } },
		{ "naomi", "naomi", ".zip .lst", "<group>arcade</group>", { "fight.zip", "race.lst" } },
		{ "gb", "gb", ".gb", "<manufacturer>Nintendo</manufacturer><release>1989</release><hardware>portable</hardware>", { "Tetris.gb", "Dr. Mario (World).gb", "The Legend.gb" } },
		{ "ports", "ports", ".sh .squashfs", "", { "Doom.sh", "Quake.squashfs/inside.sh" } },
		{ "pico8", "pico8", ".png .p8", "", { "celeste.p8", "jelpi.p8.png" } },
		{ "imageviewer", "imageviewer", ".jpg .png .pdf .ogg .mp4", "", { "cat.jpg", "book.pdf", "song.ogg", "film.mp4", "album/one.png", "album/two.mp4", "films/three.mp4" } },
		{ "empty", "nes", ".nes", "", { "readme.md" } },
		{ "wrong", "unknownplatform, snes", "", "", { "a.sfc" } },
	};

	void writeGameFile(const Folder& folder, const std::string& name)
	{
		std::string content = "content of " + name;
		if (name.ends_with(".cue"))
		{
			const std::string track = fs::path(name).stem().string() + ".bin";
			content = "FILE \"" + track + "\" BINARY\n  TRACK 01 MODE2/2352\n";
		}
		if (name == "celeste.p8")
			content = "\x89PNG\r\n\x1a\n and the rest";
		if (name == "Final.m3u")
			content = "Final (Disc 1).cue\nFinal (Disc 2).cue\n";
		if (name == "multi/One.m3u")
			content = "One (Disc 1).cue\n";
		writeFile(home / "roms" / folder.name / name, content);
	}

	std::string escaped(const std::string& text)
	{
		std::string result;
		for (const char letter : text)
			result += letter == '&' ? "&amp;" : letter == '<' ? "&lt;"
			                                                  : std::string(1, letter);
		return result;
	}

	// A field of a game, that can be wrong
	std::string fieldValue(const std::string& key)
	{
		if (key == "rating")
			return pick({ "0.8", "0.25", "1", "0", "7", "x", "0.90", "" });
		if (key == "releasedate")
			return pick({ "19920827T000000", "19980101T000000", "19700101T000000", "not-a-date", "20010304T010203", "" });
		if (key == "lastplayed")
			return pick({ "20200101T101500", "20210203T235959", "0", "" });
		if (key == "players")
			return pick({ "1", "1-2", "2+", "1-4", "4", "16", "", "many" });
		if (key == "genre")
			return pick({ "Action", "Platform", "Race, Driving", "Sports / Golf", "Role playing games", "Unknown genre", "" });
		if (key == "playcount" || key == "gametime")
			return pick({ "0", "1", "12", "3600", "90061", "-4", "x" });
		if (key == "favorite" || key == "hidden" || key == "kidgame")
			return pick({ "true", "true", "false", "1", "yes" });
		if (key == "developer" || key == "publisher")
			return pick({ "Capcom", "Nintendo", "nintendo", "SNK & co", "" });
		if (key == "lang")
			return pick({ "fr", "en,fr", "jp", "" });
		if (key == "region")
			return pick({ "eu", "us", "jp", "wr" });
		if (key == "family")
			return pick({ "Mario", "Kart", "Metal" });
		if (key == "tags")
			return pick({ "gun", "wheel", "trackball", "spinner", "vertical", "gun,wheel" });
		if (key == "cheevosId")
			return pick({ "0", "42", "-1" });
		if (key == "emulator")
			return pick({ "libretro", "alone", "missing" });
		if (key == "core")
			return pick({ "snes9x", "bsnes", "mesen", "missing" });
		if (key == "image" || key == "thumbnail" || key == "marquee" || key == "video" || key == "manual" || key == "fanart")
			return pick({ "./images/Kart (USA).png", "./images/gone.png", "~/missing.mp4", "/nowhere/a.pdf", "" });
		return pick({ "A text", "Un texte é", "a < b & c", "" });
	}

	const Texts FIELDS = { "sortname", "desc", "emulator", "core", "image", "video", "marquee", "thumbnail", "rating", "releasedate", "developer", "publisher", "genre", "arcadesystemname", "players", "favorite", "hidden", "kidgame", "playcount", "lastplayed", "gametime", "lang", "region", "fanart", "manual", "cheevosId", "family", "tags" };

	// The list of the games of a system, with games that are gone, twice there or out of place
	std::string gamelistOf(const Folder& folder)
	{
		std::string text = "<?xml version=\"1.0\"?>\n<gameList>\n";
		for (const std::string& file : folder.files)
		{
			if (oneIn(3))
				continue;
			const bool isFolder = file.find('/') != std::string::npos && oneIn(3);
			const std::string path = isFolder ? file.substr(0, file.find('/')) : file;
			const std::string kind = isFolder ? "folder" : "game";
			text += "<" + kind + "><path>";
			text += pick({ "./", "./", "./", (home / "roms" / folder.name).string() + "/", "" });
			text += escaped(path) + "</path>";
			if (!oneIn(4))
				text += "<name>" + escaped(fs::path(path).stem().string()) + " n" + std::to_string(++fileCount) + "</name>";
			for (const std::string& key : FIELDS)
				if (oneIn(4))
					text += "<" + key + ">" + escaped(fieldValue(key)) + "</" + key + ">";
			if (oneIn(8))
				text += "<unknown>kept?</unknown>";
			if (file == "Kart (Europe).sfc" && !oneIn(3))
				text += "<parent>./Kart (USA).sfc</parent>";
			if (file == "Kart (USA).sfc" && oneIn(2))
				text += "<defaultversion>./Kart (Europe).sfc</defaultversion>";
			if (file == "Action/Metal.sfc" && oneIn(3))
				text += "<parent>" + pick({ "./Kart (USA).sfc", "./Action/Metal.sfc", "./gone.sfc" }) + "</parent>";
			text += "</" + kind + ">\n";
		}
		if (oneIn(2))
			text += "<game><path>./gone.sfc</path><name>Gone</name></game>\n";
		if (oneIn(3))
			text += "<game><path>../gb/Tetris.gb</path><name>Out of place</name></game>\n<game><name>No path</name></game>\n";
		text += oneIn(12) ? "<damaged" : "</gameList>\n";
		return text;
	}

	void writeGamelist(const Folder& folder)
	{
		const std::string text = gamelistOf(folder);
		if (!oneIn(6))
			writeFile(home / "roms" / folder.name / "gamelist.xml", text);
	}

	void writeCollections()
	{
		const fs::path folder = fs::path(Paths::getDataPath()) / "collections";
		std::string list;
		for (const char* game : { "snes/Kart (USA).sfc", "gb/Tetris.gb", "mame/kof98.zip", "snes/gone.sfc", "psx/Final.m3u" })
			if (!oneIn(3))
				list += (home / "roms" / game).string() + "\n";
		if (oneIn(3))
			list += "./snes/Sports/Golf.sfc\n\n  \n";
		writeFile(folder / "custom-Best ones.cfg", list);
		if (oneIn(2))
			writeFile(folder / "custom-nothing.cfg", "");
		if (oneIn(2))
		{
			std::string rules = "<?xml version=\"1.0\"?>\n<filter name=\"Dynamic\">\n";
			rules += pick({ "<system>snes</system>", "<system>snes</system><system>gb</system>", "" });
			rules += pick({ "<favorites>TRUE</favorites>", "<genre>Action</genre>", "<text>a</text>", "<region>eu</region>" });
			writeFile(folder / "Dynamic.xcc", rules + "\n</filter>\n");
		}
	}

	void writeLibrary()
	{
		std::string systems = "<?xml version=\"1.0\"?>\n<systemList>\n";
		for (const Folder& folder : FOLDERS)
		{
			systems += "<system><name>" + folder.name + "</name>";
			if (folder.name != "gb")
				systems += "<fullname>System " + folder.name + "</fullname>";
			systems += "<path>" + (home / "roms" / folder.name).string() + "</path><extension>" + folder.extensions + "</extension><command>launch %SYSTEM% %EMULATOR% %CORE% %ROM%</command><platform>" + folder.platforms + "</platform><theme>" + folder.name + "</theme>" + folder.more + "</system>\n";
			for (const std::string& file : folder.files)
				if (!oneIn(9))
					writeGameFile(folder, file);
			writeGamelist(folder);
		}
		writeFile(fs::path(Paths::getConfigPath()) / "es_systems.cfg", systems + "</systemList>\n");
		if (oneIn(2))
			writeFile(home / "roms/snes/Kart (USA).sfc.keys", "{}");
		if (oneIn(3))
			writeFile(fs::path(Paths::getConfigPath()) / "es_systems_more.cfg", "<systemList><system><name>gb</name><fullname>Game Boy</fullname></system></systemList>\n");
		writeCollections();
	}

	void chooseSettings()
	{
		Settings& settings = *Settings::getInstance();
		for (const char* name : { "ShowHiddenFiles", "ParseGamelistOnly", "PreloadMedias", "LoadEmptySystems", "HiddenSystemsShowGames", "RemoveMultiDiskContent", "FavoritesFirst", "ShowFoldersFirst", "SaveGamelistsOnExit", "UseFileCache", "LocalArt", "ShowFilenames", "CollectionShowSystemInfo", "SortAllSystems", "GroupCloneGames", "ShowVersionSelectorOnLaunch" })
			settings.setBool(name, oneIn(2));
		Utils::FileSystem::FileSystemCache::reset();   // v4.0.0 did not tell the cache of what changed while it was not used
		const std::string folders = pick({ "always", "never", "having multiple games" });
		settings.setString("FolderViewMode", folders);
		const std::string collections = pick({ "", "all,favorites", "favorites,recent,never played", "all,arcade,2players,4players,lightguns,vertical,wheel,trackball,spinner,retroachievements" });
		settings.setString("CollectionSystemsAuto", collections);
		const std::string custom = pick({ "", "Best ones", "Best ones,Dynamic,nothing,missing" });
		settings.setString("CollectionSystemsCustom", custom);
		settings.setBool("UseCustomCollectionsSystem", oneIn(2));
		const std::string hidden = pick({ "", "", "gb", "snes;mame" });
		settings.setString("HiddenSystems", hidden);
		const std::string depth = pick({ "", "1", "2", "0" });
		settings.setString("snes.IndexDirectoryDepth", depth);
		settings.setInt("IndexDirectoryDepth", static_cast<int>(below(3)));
		const std::string sort = pick({ "", "name", "releaseDate", "manufacturer", "hardware", "subgroup" });
		settings.setString("SortSystems", sort);
		const std::string group = pick({ "", "1", "0" });
		settings.setString("arcade.ungroup", group);

		SystemConf& conf = *SystemConf::getInstance();
		const std::string emulator = pick({ "", "libretro", "alone", "missing" });
		conf.set("snes.emulator", emulator);
		const std::string core = pick({ "", "bsnes", "mesen", "missing" });
		conf.set("snes.core", core);
		conf.setBool("global.netplay", oneIn(2));
		conf.setBool("global.retroachievements", oneIn(2));
	}

	// ---- What ES says of it ----

	std::vector<SystemData*> systems()
	{
		std::vector<SystemData*> list;
		for (SystemData* system : SystemData::sSystemVector)
			if (system->getRootFolder() != nullptr)
				list.push_back(system);
		return list;
	}

	std::vector<FileData*> byPath(std::vector<FileData*> files)
	{
		std::ranges::sort(files, {}, [](FileData* file)
		    { return std::pair(file->getPath(), file->getSystem()->getName()); });
		return files;
	}

	std::vector<FileData*> games(SystemData* system)
	{
		return byPath(system->getRootFolder()->getFilesRecursive(GAME));
	}

	std::string pathOf(FileData* file)
	{
		return file == nullptr ? "(none)" : file->getPath();
	}

	Texts pathsOf(const std::vector<FileData*>& files)
	{
		Texts paths;
		for (FileData* file : files)
			paths.push_back(pathOf(file));
		return paths;
	}

	std::string flag(const char* name, bool is)
	{
		return is ? std::string("|") + name : "";
	}

	std::string valueOf(BindableProperty property)
	{
		if (property.type == BindablePropertyType::Null)
			return "null";
		if (property.type == BindablePropertyType::Bindable)
			return property.bindable == nullptr ? "no object" : "a " + property.bindable->getBindableTypeName();
		return property.toString();
	}

	const Texts GAME_PROPERTIES = { "name", "nameShort", "nameExtra", "collection", "system", "directory", "type", "stars", "folder", "virtualfolder", "placeHolder", "playerCount", "hasManual", "hasSaveState", "releaseyear", "path", "cheevos", "favorite", "hidden", "kidgame", "gunGame", "wheelGame", "verticalGame", "hasKeyboardMapping", "systemName", "image", "rating", "genre", "lang", "region", "gametime", "playcount", "players", "developer", "nothing" };
	const Texts SYSTEM_PROPERTIES = { "collection", "command", "filter", "fullName", "group", "hardwareType", "hasKeyboardMapping", "hasfilter", "isCheevosSupported", "isNetplaySupported", "manufacturer", "name", "releaseYear", "showCheevos", "showFavorites", "showFlags", "showGun", "showManual", "showParentFolder", "showSaveStates", "theme", "ascollection", "subSystems", "total", "played", "favorites", "hidden", "gamesPlayed", "mostPlayed", "gameTime", "lastPlayedDate", "nothing" };

	std::string properties(IBindable& item, const Texts& names)
	{
		std::string text;
		for (const std::string& name : names)
			text += "|" + name + "=" + valueOf(item.getProperty(name));
		return text;
	}

	std::string metadataOf(FileData* game)
	{
		const MetaDataList& data = game->getMetadata();
		std::string text = flag("changed", data.wasChanged());
		for (const auto& field : MetaDataList::getMDD())
			if (!data.get(field.id).empty())
				text += "|" + field.key + "=" + data.get(field.id);
		return text;
	}

	void describe(FileData* game)
	{
		say("  " + std::string(game->getType() == FOLDER ? "folder " : "game ") + game->getPath() + metadataOf(game));
		say("    names " + game->getName() + "|" + game->getDisplayName() + "|" + game->getCleanName() + "|" + game->getSortName() + "|" + game->getKey() + "|" + game->getSystemName() + "|" + game->getBreadCrumbPath() + "|" + game->getConfigurationName() + "|" + game->getGenre());
		say("    flags" + flag("hidden", game->getHidden()) + flag("favorite", game->getFavorite()) + flag("kid", game->getKidGame()) + flag("cheevos", game->hasCheevos()) + flag("asset", game->isArcadeAsset()) + flag("vertical", game->isVerticalArcadeGame()) + flag("gun", game->isLightGunGame()) + flag("wheel", game->isWheelGame()) + flag("trackball", game->isTrackballGame()) + flag("spinner", game->isSpinnerGame()) + flag("netplay", game->isNetplaySupported()) + flag("keys", game->hasKeyboardMapping()) + flag("compatible", game->isExtensionCompatible()) + flag("medias", game->hasAnyMedia()) + flag("versions", game->hasVersions()));
		say("    medias " + game->getThumbnailPath() + "|" + game->getImagePath() + "|" + game->getVideoPath() + "|" + game->getMarqueePath() + "|" + joined(game->getFileMedias()));
		if (game->getType() != GAME)
			return;
		const auto contents = game->getContentFiles();
		say("    emulator " + game->getEmulator(false) + "|" + game->getEmulator() + "|" + game->getCore(false) + "|" + game->getCore() + "|" + game->getlaunchCommand(false));
		say("    files " + joined({ contents.cbegin(), contents.cend() }) + "|" + pathOf(game->getParentGame()) + "|" + joined(pathsOf(game->getChildGames())) + "|" + pathOf(game->getDefaultVersion()));
	}

	void describe(SystemData* system)
	{
		say("system " + system->getName() + "|" + system->getFullName() + "|" + system->getThemeFolder() + "|" + system->getStartPath() + flag("collection", system->isCollection()) + flag("games", system->isGameSystem()) + flag("group", system->isGroupSystem()) + flag("child", system->isGroupChildSystem()) + flag("visible", system->isVisible()) + flag("hidden", system->isHidden()) + flag("netplay", system->isNetplaySupported()) + flag("cheevos", system->isCheevosSupported()) + flag("features", system->hasFeatures()) + flag("emulators", system->hasEmulatorSelection()) + flag("list", system->hasGamelist()) + flag("filenames", system->getShowFilenames()) + flag("parent", system->getShowParentFolder()) + flag("favorites first", system->getShowFavoritesFirst()));
		const auto& extensions = system->getExtensions();
		std::string line = "  " + joined({ extensions.cbegin(), extensions.cend() }) + "|";
		for (const auto platform : system->getPlatformIds())
			line += std::to_string(static_cast<int>(platform)) + " ";
		SystemData* parent = system->getParentGroupSystem();
		line += "|" + system->getSystemViewMode() + "|" + system->getFolderViewMode() + "|" + std::to_string(system->getSortId()) + "|" + std::to_string(system->getShowFlags()) + "|" + system->getEmulator() + "|" + system->getCore() + "|" + system->getDefaultEmulator() + "|" + system->getDefaultCore() + "|" + (parent != nullptr ? parent->getName() : "") + "|" + system->getNext()->getName() + "|" + system->getPrev()->getName();
		say(line);
		const GameCountInfo* count = system->getGameCountInfo();
		say("  count " + std::to_string(count->visibleGames) + " " + std::to_string(count->totalGames) + " " + std::to_string(count->playCount) + " " + std::to_string(count->favoriteCount) + " " + std::to_string(count->hiddenCount) + " " + std::to_string(count->gamesPlayed) + " " + std::to_string(count->playTime) + " " + count->lastPlayedDate);
		say("  properties" + properties(*system, SYSTEM_PROPERTIES));
	}

	// The games are in the order that the player sees: no two names are the same
	void showList(SystemData* system)
	{
		const auto names = [](const std::vector<FileData*>& files)
		{
			Texts list;
			for (FileData* file : files)
				list.push_back(file->getName());
			return list;
		};
		if (system->getSortId() <= FileSorts::FILENAME_DESCENDING)
			say("  shows " + joined(names(system->getRootFolder()->getChildrenListToDisplay()), false));
		else
			say("  shows, in any order, " + joined(names(system->getRootFolder()->getChildrenListToDisplay())));
		say("  flat " + joined(pathsOf(system->getRootFolder()->getFlatGameList(true, system))));
	}

	void describeAll()
	{
		for (SystemData* system : systems())
		{
			describe(system);
			showList(system);
			if (system->isCollection() || system->isGroupSystem())
				say("  games " + joined(pathsOf(games(system))));
			else
				for (FileData* file : byPath(system->getRootFolder()->getFilesRecursive(GAME | FOLDER)))
					describe(file);
		}
		const auto& collections = CollectionSystemManager::get()->getAutoCollectionSystems();
		for (const auto& [name, data] : collections)
			if (data.isEnabled)
				say("collection " + name + flag("populated", data.isPopulated) + "|" + data.decl.longName);
		for (const auto& [name, data] : CollectionSystemManager::get()->getCustomCollectionSystems())
			say("custom " + name + flag("enabled", data.isEnabled) + flag("dynamic", data.filteredIndex != nullptr) + flag("populated", data.isPopulated) + flag("to save", data.needsSave) + "|" + joined(pathsOf(games(data.system))));
	}

	// A list of games as it is on the disk, whatever the order of its games
	void showFile(const fs::path& file)
	{
		const std::string text = readFile(file);
		std::multiset<std::string> items;
		std::string item;
		std::istringstream stream(text);
		for (std::string line; std::getline(stream, line);)
		{
			item += line;
			const size_t start = line.find_first_not_of(" \t");
			if (start == std::string::npos || (start <= 1 && (line.find("</") == start || line.find("/>") != std::string::npos || line.find("</game>") != std::string::npos || line.find("</folder>") != std::string::npos || line[start] != '<')))
				items.insert(std::exchange(item, ""));
		}
		items.insert(item);
		say("file " + file.string());
		for (const std::string& part : items)
			if (!part.empty())
				say("  " + part);
	}

	void showFiles()
	{
		std::set<fs::path> files;
		for (const auto& entry : fs::recursive_directory_iterator(home))
		{
			const std::string name = entry.path().filename().string();
			const std::string path = entry.path().string();
			if (entry.is_regular_file() && (name.starts_with("gamelist") || path.find("/collections/") != std::string::npos || path.find("recovery") != std::string::npos))
				files.insert(entry.path());
		}
		for (const fs::path& file : files)
			showFile(file);
	}

	// ---- What the player does ----

	SystemData* anySystem()
	{
		const auto all = systems();
		return all.empty() ? nullptr : all[below(all.size())];
	}

	SystemData* realSystem()
	{
		std::vector<SystemData*> list;
		for (SystemData* system : systems())
			if (system->isGameSystem() && !system->isCollection() && !system->isGroupSystem() && !games(system).empty())
				list.push_back(system);
		return list.empty() ? nullptr : list[below(list.size())];
	}

	FileData* anyGame(SystemData* system)
	{
		const auto all = system != nullptr ? games(system) : std::vector<FileData*>();
		return all.empty() ? nullptr : all[below(all.size())];
	}

	void changeGame()
	{
		FileData* game = anyGame(realSystem());
		if (game == nullptr)
			return;
		for (size_t count = 1 + below(4); count > 0; --count)
		{
			const std::string key = pick(FIELDS);
			const std::string value = fieldValue(key);
			say("set " + key + " of " + game->getPath() + " to " + value);
			game->getMetadata().set(key, value);
		}
		if (oneIn(3))
			game->getMetadata().set(MetaDataId::Name, "Renamed " + std::to_string(++fileCount));
		if (oneIn(4))
			game->detectLanguageAndRegion(oneIn(2));
		game->getSystem()->removeFromIndex(game);
		game->getSystem()->addToIndex(game);
		CollectionSystemManager::get()->refreshCollectionSystems(game);
		say(std::string("  recovery ") + (saveToGamelistRecovery(game) ? "written" : "not written"));
		describe(game);
		game->getSystem()->updateDisplayedGameCount();
	}

	void toggle()
	{
		FileData* game = anyGame(realSystem());
		if (game == nullptr)
			return;
		const std::string collection = pick({ "", "favorites", "Best ones", "nothing", "missing" });
		say("toggle " + game->getPath() + " in " + collection + (CollectionSystemManager::get()->toggleGameInCollection(game, collection) ? ": done" : ": no"));
		say("  now" + flag("favorite", game->getFavorite()) + flag("in it", CollectionSystemManager::get()->inInCustomCollection(game, collection)));
	}

	void changeCollections()
	{
		CollectionSystemManager& manager = *CollectionSystemManager::get();
		const std::string typed = pick({ "Mine", "Best ones", "a/b: c?", "all", "" });
		const std::string name = manager.getValidNewCollectionName(typed);
		say("new collection " + typed + " is " + name);
		if (oneIn(2) && !name.empty())
		{
			manager.addNewCustomCollection(name);
			Settings::getInstance()->setString("CollectionSystemsCustom", Settings::getInstance()->getString("CollectionSystemsCustom") + "," + name);
		}
		if (oneIn(4))
		{
			auto custom = manager.getCustomCollectionSystems();
			const auto found = custom.find("nothing");
			if (found != custom.end())
				say(std::string("delete a collection") + (manager.deleteCustomCollection(&found->second) ? ": done" : ": no"));
		}
		if (oneIn(2))
			Settings::getInstance()->setString("CollectionSystemsAuto", pick({ "", "all", "favorites,recent", "arcade,2players" }));
		manager.loadEnabledListFromSettings();
		manager.updateSystemsList();
		Texts names;
		for (SystemData* system : systems())
			names.push_back(system->getName());
		say("  systems " + joined(names, false));
	}

	void filter()
	{
		SystemData* system = anySystem();
		if (system == nullptr)
			return;
		FileFilterIndex* index = system->getIndex(true);
		say("filters of " + system->getName());
		const std::vector<FilterIndexType> types = { GENRE_FILTER, FAMILY_FILTER, PLAYER_FILTER, PUBDEV_FILTER, RATINGS_FILTER, YEAR_FILTER, KIDGAME_FILTER, HIDDEN_FILTER, PLAYED_FILTER, LANG_FILTER, REGION_FILTER, FAVORITES_FILTER, CHEEVOS_FILTER, HASMEDIA_FILTER, TAG_FILTER };
		for (const FilterIndexType type : types)
			say("  values " + std::to_string(static_cast<int>(type)) + " " + joined(index->getKnownValues(type), false));
		for (size_t count = 1 + below(2); count > 0; --count)
		{
			const FilterIndexType type = types[below(types.size())];
			const Texts known = index->getKnownValues(type);
			if (known.empty())
				continue;
			Texts chosen = { known[below(known.size())] };
			if (oneIn(3))
				chosen.push_back("not a value");
			say("  choose " + std::to_string(static_cast<int>(type)) + " " + joined(chosen));
			index->setFilter(type, &chosen);
		}
		if (oneIn(3))
		{
			const std::string typed = pick({ "a", "kart", "É", "zz", "kof" });
			index->setTextFilter(typed, oneIn(2));
			say("  search " + typed);
		}
		say("  " + index->getDisplayLabel(true) + flag("filtered", index->isFiltered()));
		for (FileData* game : games(system))
			if (const int score = index->showFile(game); score != 0)
				say("  " + std::to_string(score) + " " + game->getPath());
		system->updateDisplayedGameCount();
		describe(system);
		showList(system);
		if (!oneIn(4))
			system->resetFilters();
		system->updateDisplayedGameCount();
	}

	void sort()
	{
		SystemData* system = anySystem();
		if (system == nullptr)
			return;
		const auto all = byPath(system->getRootFolder()->getFilesRecursive(GAME | FOLDER));
		say("sorts of " + system->getName());
		for (const auto& type : FileSorts::getSortTypes())
			// the dates of the files are the ones of now
			if (type.id != FileSorts::FILECREATION_DATE_ASCENDING && type.id != FileSorts::FILECREATION_DATE_DESCENDING)
			{
				auto files = all;
				FileSorts::Rules rules;
				rules.favoritesFirst = oneIn(3);
				rules.foldersFirst = oneIn(3);
				FileSorts::sort(files, static_cast<unsigned int>(type.id), rules);
				say("  " + std::to_string(type.id) + " " + type.description + ": " + joined(pathsOf(files), false));
			}
		system->setSortId(static_cast<unsigned int>(below(20)));
		showList(system);
	}

	// As GuiGamelistOptions does
	void removeGame()
	{
		FileData* game = anyGame(realSystem());
		if (game == nullptr)
			return;
		SystemData* system = game->getSystem();
		say("delete " + game->getPath());
		CollectionSystemManager::get()->deleteCollectionFiles(game);
		if (oneIn(2))
			game->deleteGameFiles();
		system->getRootFolder()->removeFromVirtualFolders(game);
		system->removeFromIndex(game);
		const std::string path = game->getPath();
		delete game;
		system->updateDisplayedGameCount();
		say("  is there " + pathOf(system->getRootFolder()->FindByPath(path)) + flag("on the disk", fs::exists(path)));
		describe(system);
		showList(system);
	}

	std::unordered_map<std::string, FileData*> knownFiles(SystemData* system)
	{
		std::unordered_map<std::string, FileData*> files;
		for (FileData* file : system->getRootFolder()->getFilesRecursive(GAME | FOLDER))
			files[file->getPath()] = file;
		return files;
	}

	// As the web server does with the list that a scraper sends
	void receiveList()
	{
		SystemData* system = realSystem();
		const auto folder = std::ranges::find_if(FOLDERS, [system](const Folder& known)
		    { return system != nullptr && known.name == system->getName(); });
		if (folder == FOLDERS.cend())
			return;
		auto files = knownFiles(system);
		const size_t count = files.size();
#if __has_include("GamelistHost.h")
		const auto added = receiveGamelist(system, gamelistOf(*folder), files);
#else   // v4.0.0
		const auto added = loadGamelistFile(gamelistOf(*folder), system, files, SIZE_MAX, false);
#endif
		say("receive a list for " + system->getName() + ": " + joined(pathsOf(added), false) + flag("new games", files.size() > count));
		for (FileData* file : added)
			file->getMetadata().setDirty();
		updateGamelist(system);
		describe(system);
		showFiles();
	}

	// For a command with %GAMEINFOXML%
	void writeGameInfo()
	{
		FileData* game = anyGame(anySystem());
		if (game == nullptr)
			return;
		const fs::path path = home / "info" / "game.xml";
		const bool isWhole = !oneIn(4);
		say("write " + game->getPath() + (saveToXml(game, path.string(), isWhole) ? "" : ": no"));
		if (fs::exists(path))
			showFile(path);
		fs::remove(path);
		say(std::string("  recovery") + (removeFromGamelistRecovery(game) ? " removed" : ""));
	}

	void addGame()
	{
		SystemData* system = realSystem();
		if (system == nullptr)
			return;
		const auto& extensions = system->getExtensions();
		const std::string number = std::to_string(++fileCount);
		std::string name = pick({ "", "new folder/", "Action/" });
		name += "New " + number;
		name += oneIn(5) ? ".nothing" : *extensions.cbegin();
		const fs::path path = fs::path(system->getStartPath()) / name;
		writeFile(path, "a new game");
		auto files = knownFiles(system);
		FileData* game = findOrCreateGame(system, oneIn(8) ? "/elsewhere/a.sfc" : path.string(), files);
		say("add " + path.string() + ": " + pathOf(game));
		if (game == nullptr)
			return;
		system->addToIndex(game);
		CollectionSystemManager::get()->refreshCollectionSystems(game);
		system->updateDisplayedGameCount();
		describe(game);
		describe(system);
	}

	void writeLists()
	{
		SystemData* system = realSystem();
		if (system == nullptr)
			return;
		const size_t what = below(5);
		say("lists of " + system->getName() + " " + std::to_string(what) + flag("dirty", hasDirtyFile(system)));
		if (what == 0)
			cleanupGamelist(system);
		else if (what == 1)
			packGamelist(system);
		else if (what == 2)
			resetGamelistUsageData(system);
		else
			updateGamelist(system);
		say("  then" + flag("dirty", hasDirtyFile(system)) + flag("any", SystemData::hasDirtySystems()));
		showFiles();
	}

	void look()
	{
		SystemData* system = realSystem();
		FileData* game = anyGame(system);
		if (game == nullptr)
			return;
		say("look at " + game->getPath() + properties(*game, GAME_PROPERTIES));
		std::stack<FileData*> stack;
		const auto list = system->getRootFolder()->findChildrenListToDisplayAtCursor(game, stack);
		say("  at the cursor " + (list != nullptr ? joined(pathsOf(*list)) : "nothing") + ", depth " + std::to_string(stack.size()));
		const std::string key = pick({ "crc32", "md5" });
		key == "md5" ? game->checkMd5(oneIn(2)) : game->checkCrc32(oneIn(2));
		say("  " + key + " " + game->getMetadata().get(key));
		if (oneIn(3))
		{
			game->setEmulator(pick({ "", "libretro", "alone" }));
			game->setCore(pick({ "", "bsnes" }));
		}
		if (game->hasVersions())
		{
			const auto children = byPath(game->getVersionGroupParent()->getChildGames());
			game->getVersionGroupParent()->setDefaultVersion(oneIn(3) || children.empty() ? nullptr : children[below(children.size())]);
		}
		describe(game);
		FileData* other = anyGame(anySystem());
		if (other != nullptr)
			say("other " + other->getPath() + properties(*other, GAME_PROPERTIES));
	}

	// What the menu of the versions of a game shows
	void showVersions()
	{
		SystemData* system = realSystem();
		if (system == nullptr)
			return;
		const auto all = games(system);
		say("versions of " + system->getName());
		for (FileData* game : all)
		{
			const auto versions = GameVersions::versionsOf(game);
			std::string line = "  " + game->getPath() + ":" + flag("asks", game->askVersionAtLaunch());
			for (FileData* version : versions)
				line += " " + version->getPath() + "|" + GameVersions::label(version) + "|" + GameVersions::badges(version);
			say(line);
			const auto extensions = GameVersions::parentExtensions(game);
			say("    " + joined({ extensions.cbegin(), extensions.cend() }) + "|" + pathOf(game->getMediaParentGame()));
			for (FileData* other : all)
				if (other != game && GameVersions::isEntryOf(game, other))
					say("    stands for " + other->getPath());
		}
		say("  hidden " + joined(pathsOf([&]
		                      {
			                       const auto hidden = GameVersions::hiddenVersions(all, oneIn(2));
			                       return std::vector<FileData*>(hidden.cbegin(), hidden.cend()); }())));
	}

	// ES starts again, with other settings or not
	void restart()
	{
		if (!oneIn(3))
			for (SystemData* system : systems())
				if (!system->isCollection() && !system->isGroupSystem())
					updateGamelist(system);
		if (oneIn(2))
			chooseSettings();
		SystemData::resetSettings();
		FileData::resetSettings();
		CollectionSystemManager::get()->loadEnabledListFromSettings();
		CollectionSystemManager::deinit();
		CollectionSystemManager::init(window);
		say(std::string("load ") + (SystemData::loadConfig(nullptr) ? "done" : "failed"));
		describeAll();
	}
}   // namespace

// library_scenario <folder> <number of the story> <port, not used>
int main(int argc, char* argv[])
{
	if (argc < 3)
		return 2;
	home = argv[1];
	generator.seed(std::strtoull(argv[2], nullptr, 10));
	report.open(home / "report.txt");

	Paths::createUserDirectories();
	SystemConf::getInstance()->set("system.language", "en_US");
	chooseSettings();
	Settings::getInstance()->setString("UIMode", pick({ "Full", "Full", "Full", "Kiosk", "Kid" }));   // afterwards, ES would draw its page again
	Settings::getInstance()->setString("LogLevel", "debug");
	Settings::getInstance()->setBool("ThreadedLoading", false);
	Log::init();
	writeLibrary();
	MetaDataList::initMetadata();
	Genres::init();
	window = new Window();
	CollectionSystemManager::init(window);
	ViewController::init(window);
	say(std::string("load ") + (SystemData::loadConfig(nullptr) ? "done" : "failed"));
	describeAll();

	const std::vector<std::function<void()>> actions = { changeGame, changeGame, changeGame, toggle, toggle, changeCollections, filter, filter, sort, sort, removeGame, addGame, addGame, writeLists, writeLists, receiveList, writeGameInfo, look, look, look, showVersions, showVersions, restart };
	for (int step = 0; step < 40; ++step)
		actions[below(actions.size())]();
	restart();
	showFiles();
	Log::close();
	report.close();
	std::_Exit(0);   // what is left of ES needs its window
}
