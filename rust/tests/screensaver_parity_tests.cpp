// Compares the screensaver logic now in Rust with the C++ it replaced (reference/OldScreensaver.h).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldScreensaver.h"

#include "es_rust_screensaver.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::string currentCase;

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 40)
			printf("FAILED [%s] %s\n", currentCase.c_str(), what.c_str());
	}

	std::string join(const std::vector<std::string>& values, const char* separator)
	{
		std::string out;
		for (size_t i = 0; i < values.size(); ++i)
		{
			if (i != 0)
				out += separator;
			out += values[i];
		}
		return out;
	}

	struct FakeGame
	{
		std::string videoPath;
		std::string imagePath;
		std::string marqueePath;
		std::string path;
		std::string name;
		std::string systemName;
		std::string systemFullName;
		std::string sourceSystemName;
		std::string sourceSystemFullName;
		bool isRemote = false;
	};

	struct FakeWorld : OldScreensaver::World
	{
		std::map<std::string, std::string> stringSettings;
		std::map<std::string, bool> boolSettings;
		std::map<std::string, int> intSettings;
		std::map<std::string, std::string> systemConfValues;
		std::map<std::string, std::string> files;
		std::set<std::string> directories;
		std::map<std::string, std::vector<std::string>> dirContents;
		std::string fontPath = "/theme/font.ttf";
		float letterBase = 2.4f;
		float letterScale = 0.75f;
		int64_t currentTime = 1700000000;
		std::string currentLanguage = "en_US";
		std::string screenshot = "/shots";
		std::mt19937 rng;
		std::vector<OldScreensaver::SystemInfo> systemList;
		std::map<uint64_t, std::vector<uint64_t>> systemGames;
		std::map<uint64_t, FakeGame> games;
		std::map<uint64_t, std::vector<OldScreensaver::DecorationSet>> decorations;
		OldScreensaver::Viewing view = OldScreensaver::Viewing::Other;
		uint64_t cursor = 0;
		std::string selectedSystem = "nes";
		bool canSuspend = false;
		int power = 10000;
		bool suspended = false;
		std::vector<std::string> trace;

		FakeWorld() : rng(12345) {}

		std::string settingString(const std::string& name) override
		{
			auto it = stringSettings.find(name);
			return it == stringSettings.end() ? std::string() : it->second;
		}
		bool settingBool(const std::string& name) override
		{
			auto it = boolSettings.find(name);
			return it == boolSettings.end() ? false : it->second;
		}
		int settingInt(const std::string& name) override
		{
			auto it = intSettings.find(name);
			return it == intSettings.end() ? 0 : it->second;
		}
		std::string systemConf(const std::string& name) override
		{
			auto it = systemConfValues.find(name);
			return it == systemConfValues.end() ? std::string() : it->second;
		}
		int random(int max) override
		{
			int value = 0;
			if (max > 1)
			{
				std::uniform_int_distribution<int> distribution(0, max - 1);
				value = distribution(rng);
			}
			trace.push_back("random(" + std::to_string(max) + ")=" + std::to_string(value));
			return value;
		}
		void log(OldScreensaver::Level level, const std::string& message) override
		{
			trace.push_back(std::string("log:") + (level == OldScreensaver::Level::Error ? "error:" : "debug:") + message);
		}
		int64_t now() override
		{
			return currentTime;
		}
		std::string formatTime(int64_t timestamp, const std::string& format) override
		{
			trace.push_back("format(" + std::to_string(timestamp) + "," + format + ")");
			const time_t stamp = static_cast<time_t>(timestamp);
			struct tm* info = std::localtime(&stamp);
			char buffer[64] = {};
			if (info != nullptr)
				std::strftime(buffer, sizeof(buffer), format.c_str(), info);
			return std::string(buffer);
		}
		std::string language() override
		{
			return currentLanguage;
		}
		bool exists(const std::string& path) override
		{
			return files.count(path) != 0 || directories.count(path) != 0;
		}
		bool isDirectory(const std::string& path) override
		{
			return directories.count(path) != 0;
		}
		bool isRegularFile(const std::string& path) override
		{
			return files.count(path) != 0;
		}
		std::vector<std::string> dirContent(const std::string& dir, bool recursive) override
		{
			trace.push_back("dir(" + dir + "," + (recursive ? "1" : "0") + ")");
			auto it = dirContents.find(dir);
			return it == dirContents.end() ? std::vector<std::string>() : it->second;
		}
		std::string readText(const std::string& path) override
		{
			auto it = files.find(path);
			return it == files.end() ? std::string() : it->second;
		}
		std::string screenshotPath() override
		{
			return screenshot;
		}
		std::string menuFontPath() override
		{
			return fontPath;
		}
		float letterHeight(int size, const std::string& path) override
		{
			trace.push_back("height(" + std::to_string(size) + "," + path + ")");
			return static_cast<float>(size) * letterScale + letterBase;
		}
		std::vector<OldScreensaver::SystemInfo> systems() override
		{
			return systemList;
		}
		std::vector<uint64_t> filesRecursive(uint64_t system) override
		{
			auto it = systemGames.find(system);
			return it == systemGames.end() ? std::vector<uint64_t>() : it->second;
		}
		const FakeGame& game(uint64_t id)
		{
			static const FakeGame empty;
			auto it = games.find(id);
			return it == games.end() ? empty : it->second;
		}
		std::string gameVideoPath(uint64_t id) override
		{
			return game(id).videoPath;
		}
		std::string gameImagePath(uint64_t id) override
		{
			return game(id).imagePath;
		}
		std::string gameMarqueePath(uint64_t id) override
		{
			return game(id).marqueePath;
		}
		std::string gamePath(uint64_t id) override
		{
			return game(id).path;
		}
		std::string gameName(uint64_t id) override
		{
			return game(id).name;
		}
		std::string gameSystemName(uint64_t id) override
		{
			return game(id).systemName;
		}
		std::string gameSystemFullName(uint64_t id) override
		{
			return game(id).systemFullName;
		}
		std::string gameSourceSystemName(uint64_t id) override
		{
			return game(id).sourceSystemName;
		}
		std::string gameSourceSystemFullName(uint64_t id) override
		{
			return game(id).sourceSystemFullName;
		}
		bool gameIsRemote(uint64_t id) override
		{
			return game(id).isRemote;
		}
		std::vector<OldScreensaver::DecorationSet> decorationSets(uint64_t id) override
		{
			auto it = decorations.find(id);
			return it == decorations.end() ? std::vector<OldScreensaver::DecorationSet>() : it->second;
		}
		void fireEvent(const std::string& name, const std::vector<std::string>& args) override
		{
			trace.push_back("event:" + name + "(" + join(args, "|") + ")");
		}
		OldScreensaver::Viewing viewing() override
		{
			return view;
		}
		uint64_t gameListCursor() override
		{
			return cursor;
		}
		std::string selectedSystemName() override
		{
			return selectedSystem;
		}
		bool suspendSupported() override
		{
			return canSuspend;
		}
		void suspend() override
		{
			suspended = true;
			trace.push_back("suspend");
		}
		int powerMode() override
		{
			return power;
		}
		void powerSaverRunning(bool running) override
		{
			trace.push_back(std::string("power:") + (running ? "1" : "0"));
		}
		void audioDeinit() override
		{
			trace.push_back("audio:deinit");
		}
		void audioInit() override
		{
			trace.push_back("audio:init");
		}
		void audioChangePlaylist() override
		{
			trace.push_back("audio:playlist");
		}
		void audioPlayRandomMusic() override
		{
			trace.push_back("audio:random");
		}
	};

	// Callbacks of EsSaverHost that forward to a FakeWorld.
	void give(const std::string& value, void* out, EsAppend add) noexcept
	{
		if (!value.empty())
			add(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	OldScreensaver::World* worldOf(void* context)
	{
		return static_cast<OldScreensaver::World*>(context);
	}

	void cbSettingString(void* context, EsText name, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->settingString(text(name)), out, add);
	}
	bool cbSettingBool(void* context, EsText name) noexcept
	{
		return worldOf(context)->settingBool(text(name));
	}
	int32_t cbSettingInt(void* context, EsText name) noexcept
	{
		return worldOf(context)->settingInt(text(name));
	}
	void cbSystemConf(void* context, EsText name, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->systemConf(text(name)), out, add);
	}
	int32_t cbRandom(void* context, int32_t max) noexcept
	{
		return worldOf(context)->random(max);
	}
	void cbLog(void* context, EsSaverLevel level, EsText message) noexcept
	{
		worldOf(context)->log(level == ES_SAVER_ERROR ? OldScreensaver::Level::Error : OldScreensaver::Level::Debug, text(message));
	}
	int64_t cbNow(void* context) noexcept
	{
		return worldOf(context)->now();
	}
	void cbFormatTime(void* context, int64_t timestamp, EsText format, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->formatTime(timestamp, text(format)), out, add);
	}
	void cbLanguage(void* context, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->language(), out, add);
	}
	bool cbExists(void* context, EsText path) noexcept
	{
		return worldOf(context)->exists(text(path));
	}
	bool cbIsDirectory(void* context, EsText path) noexcept
	{
		return worldOf(context)->isDirectory(text(path));
	}
	bool cbIsRegularFile(void* context, EsText path) noexcept
	{
		return worldOf(context)->isRegularFile(text(path));
	}
	void cbDirContent(void* context, EsText dir, bool recursive, void* out, EsSaverAddPath add) noexcept
	{
		for (const std::string& path : worldOf(context)->dirContent(text(dir), recursive))
			add(out, view(path));
	}
	void cbReadText(void* context, EsText path, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->readText(text(path)), out, add);
	}
	void cbScreenshotPath(void* context, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->screenshotPath(), out, add);
	}
	void cbMenuFontPath(void* context, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->menuFontPath(), out, add);
	}
	float cbLetterHeight(void* context, int32_t size, EsText fontPath) noexcept
	{
		return worldOf(context)->letterHeight(size, text(fontPath));
	}
	void cbSystems(void* context, void* out, EsSaverAddSystem add) noexcept
	{
		for (const OldScreensaver::SystemInfo& s : worldOf(context)->systems())
			add(out, s.id, s.isGameSystem, s.isCollection, s.hasImageViewerPlatform, s.hasIgnorePlatform);
	}
	void cbFilesRecursive(void* context, uint64_t system, void* out, EsSaverAddGame add) noexcept
	{
		for (uint64_t game : worldOf(context)->filesRecursive(system))
			add(out, game);
	}
	void cbGameVideoPath(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gameVideoPath(game), out, add);
	}
	void cbGameImagePath(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gameImagePath(game), out, add);
	}
	void cbGameMarqueePath(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gameMarqueePath(game), out, add);
	}
	void cbGamePath(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gamePath(game), out, add);
	}
	void cbGameName(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gameName(game), out, add);
	}
	void cbGameSystemName(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gameSystemName(game), out, add);
	}
	void cbGameSystemFullName(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gameSystemFullName(game), out, add);
	}
	void cbGameSourceSystemName(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gameSourceSystemName(game), out, add);
	}
	void cbGameSourceSystemFullName(void* context, uint64_t game, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->gameSourceSystemFullName(game), out, add);
	}
	bool cbGameIsRemote(void* context, uint64_t game) noexcept
	{
		return worldOf(context)->gameIsRemote(game);
	}
	void cbDecorationSets(void* context, uint64_t game, void* out, EsSaverAddDecoration add) noexcept
	{
		for (const OldScreensaver::DecorationSet& set : worldOf(context)->decorationSets(game))
			add(out, view(set.name), view(set.path), view(set.imageUrl));
	}
	void cbFireEvent(void* context, EsText name, EsTexts args) noexcept
	{
		std::vector<std::string> values;
		for (size_t i = 0; i < args.count; ++i)
			values.push_back(text(args.items[i]));
		worldOf(context)->fireEvent(text(name), values);
	}
	uint8_t cbViewing(void* context) noexcept
	{
		switch (worldOf(context)->viewing())
		{
		case OldScreensaver::Viewing::GameList:
			return 1;
		case OldScreensaver::Viewing::SystemSelect:
			return 2;
		default:
			return 0;
		}
	}
	uint64_t cbGameListCursor(void* context) noexcept
	{
		return worldOf(context)->gameListCursor();
	}
	void cbSelectedSystemName(void* context, void* out, EsAppend add) noexcept
	{
		give(worldOf(context)->selectedSystemName(), out, add);
	}
	bool cbSuspendSupported(void* context) noexcept
	{
		return worldOf(context)->suspendSupported();
	}
	void cbSuspend(void* context) noexcept
	{
		worldOf(context)->suspend();
	}
	int32_t cbPowerMode(void* context) noexcept
	{
		return worldOf(context)->powerMode();
	}
	void cbPowerSaverRunning(void* context, bool running) noexcept
	{
		worldOf(context)->powerSaverRunning(running);
	}
	void cbAudioDeinit(void* context) noexcept
	{
		worldOf(context)->audioDeinit();
	}
	void cbAudioInit(void* context) noexcept
	{
		worldOf(context)->audioInit();
	}
	void cbAudioChangePlaylist(void* context) noexcept
	{
		worldOf(context)->audioChangePlaylist();
	}
	void cbAudioPlayRandomMusic(void* context) noexcept
	{
		worldOf(context)->audioPlayRandomMusic();
	}

	EsSaverHost hostFor(FakeWorld& world)
	{
		EsSaverHost host = {};
		host.context = &world;
		host.settingString = cbSettingString;
		host.settingBool = cbSettingBool;
		host.settingInt = cbSettingInt;
		host.systemConf = cbSystemConf;
		host.random = cbRandom;
		host.log = cbLog;
		host.now = cbNow;
		host.formatTime = cbFormatTime;
		host.language = cbLanguage;
		host.exists = cbExists;
		host.isDirectory = cbIsDirectory;
		host.isRegularFile = cbIsRegularFile;
		host.dirContent = cbDirContent;
		host.readText = cbReadText;
		host.screenshotPath = cbScreenshotPath;
		host.menuFontPath = cbMenuFontPath;
		host.letterHeight = cbLetterHeight;
		host.systems = cbSystems;
		host.filesRecursive = cbFilesRecursive;
		host.gameVideoPath = cbGameVideoPath;
		host.gameImagePath = cbGameImagePath;
		host.gameMarqueePath = cbGameMarqueePath;
		host.gamePath = cbGamePath;
		host.gameName = cbGameName;
		host.gameSystemName = cbGameSystemName;
		host.gameSystemFullName = cbGameSystemFullName;
		host.gameSourceSystemName = cbGameSourceSystemName;
		host.gameSourceSystemFullName = cbGameSourceSystemFullName;
		host.gameIsRemote = cbGameIsRemote;
		host.decorationSets = cbDecorationSets;
		host.fireEvent = cbFireEvent;
		host.viewing = cbViewing;
		host.gameListCursor = cbGameListCursor;
		host.selectedSystemName = cbSelectedSystemName;
		host.suspendSupported = cbSuspendSupported;
		host.suspend = cbSuspend;
		host.powerMode = cbPowerMode;
		host.powerSaverRunning = cbPowerSaverRunning;
		host.audioDeinit = cbAudioDeinit;
		host.audioInit = cbAudioInit;
		host.audioChangePlaylist = cbAudioChangePlaylist;
		host.audioPlayRandomMusic = cbAudioPlayRandomMusic;
		return host;
	}

	EsSaverScreen screenFor(int width, int height, float proportion, bool vertical)
	{
		return { width, height, proportion, vertical };
	}

	EsSaverStart callStart(EsSaver* saver, const EsSaverHost& host, std::string& path)
	{
		EsSaverStart out = {};
		path.clear();
		es_saver_start(saver, &host, &out, &path, append);
		return out;
	}

	void compareTrace(const FakeWorld& oldWorld, const FakeWorld& newWorld)
	{
		check(oldWorld.trace == newWorld.trace, "side-effect trace");
		if (oldWorld.trace != newWorld.trace && failures <= 40)
		{
			const size_t count = std::min(oldWorld.trace.size(), newWorld.trace.size());
			size_t at = 0;
			while (at < count && oldWorld.trace[at] == newWorld.trace[at])
				++at;
			printf("  trace differs at %zu: old='%s' new='%s'\n", at,
			    at < oldWorld.trace.size() ? oldWorld.trace[at].c_str() : "<end>",
			    at < newWorld.trace.size() ? newWorld.trace[at].c_str() : "<end>");
		}
	}

	std::string stateText(const EsSaver* saver, bool video)
	{
		std::string out;
		if (video)
			es_saver_game_name(saver, &out, append);
		else
			es_saver_system_name(saver, &out, append);
		return out;
	}

	void compareSaverState(const OldScreensaver::ScreenSaver& old, EsSaver* now)
	{
		check(static_cast<uint8_t>(old.state) == es_saver_state(now), "state");
		check(old.opacity == es_saver_opacity(now), "opacity");
		check(old.timer == es_saver_timer(now), "timer");
		check(old.videoChangeTime == es_saver_video_change_time(now), "video change time");
		check(old.loadingNext == es_saver_loading_next(now), "loading next");
		check(old.hasVideo == es_saver_has_video(now), "has video");
		check(old.hasImage == es_saver_has_image(now), "has image");
		check(old.hasFadingImage == es_saver_has_fading_image(now), "has fading image");
		const uint64_t oldGame = old.currentGameSet ? old.currentGame : 0;
		check(oldGame == es_saver_current_game(now), "current game");
		check(old.gameName == stateText(now, true), "mGameName");
		check(old.systemName == stateText(now, false), "mSystemName");
		for (bool video : { false, true })
		{
			check(old.gamesWithImages.size() == es_saver_media_count(now, false), "images list count");
			check(old.gamesWithVideos.size() == es_saver_media_count(now, true), "videos list count");
			check(old.gamesWithImagesLoaded == es_saver_media_loaded(now, false), "images loaded");
			check(old.gamesWithVideosLoaded == es_saver_media_loaded(now, true), "videos loaded");
			(void)video;
		}
	}

	void compareStart(const OldScreensaver::StartResult& old, const EsSaverStart& now, const std::string& oldPath, const std::string& newPath)
	{
		check(old.cancelScreenSaver == now.cancelScreenSaver, "start cancel");
		check(old.fadingFromImage == now.fadingFromImage, "start fading");
		check(static_cast<uint8_t>(old.media) == now.media, "start media");
		check(oldPath == newPath, "start path");
	}

	void compareSystemRender(const OldScreensaver::RenderPlan& old, const EsSaverRender& now)
	{
		check(static_cast<uint8_t>(old.kind) == now.kind, "render kind");
		check(old.drawVideo == now.drawVideo, "render draw video");
		check(old.videoOpacity == now.videoOpacity, "render video opacity");
		check(old.drawFadingImage == now.drawFadingImage, "render fading image");
		check(old.drawImage == now.drawImage, "render image");
		check(old.imageRectColor == now.imageRectColor, "render image rect");
		check(old.imageOpacity == now.imageOpacity, "render image opacity");
		check(old.staticColor == now.staticColor, "render static color");
	}

	void compareLabel(const OldScreensaver::LabelPlan& old, const EsSaverLabelPlan& now, const std::string& name)
	{
		check(old.present == now.present, name + " present");
		check(old.x == now.x, name + " x");
		check(old.y == now.y, name + " y");
		check(old.width == now.width, name + " width");
		check(old.height == now.height, name + " height");
		check(old.fontSize == now.fontSize, name + " font size");
		check(old.color == now.color, name + " color");
		check(old.glowColor == now.glowColor, name + " glow color");
		check(old.glowSize == now.glowSize, name + " glow size");
		check(old.useFontObject == now.useFontObject, name + " font object");
		check(old.horizontal == now.horizontal, name + " horizontal");
	}

	std::string gameText(const EsGameSaver* state, void (*getter)(const EsGameSaver*, void*, EsAppend))
	{
		std::string out;
		getter(state, &out, append);
		return out;
	}

	void compareGamePlan(const OldScreensaver::GameSaver& old, EsGameSaver* now, const EsSaverGamePlan& plan)
	{
		const OldScreensaver::GamePlan expected = old.plan();
		check(expected.viewportX == plan.viewportX, "game viewport x");
		check(expected.viewportY == plan.viewportY, "game viewport y");
		check(expected.viewportWidth == plan.viewportWidth, "game viewport width");
		check(expected.viewportHeight == plan.viewportHeight, "game viewport height");
		compareLabel(expected.date, plan.date, "date");
		compareLabel(expected.time, plan.time, "time");
		compareLabel(expected.gameLabel, plan.gameLabel, "game label");
		compareLabel(expected.systemLabel, plan.systemLabel, "system label");
		check(expected.hasDecoration == plan.hasDecoration, "has decoration");
		check(expected.decorationX == plan.decorationX, "decoration x");
		check(expected.decorationY == plan.decorationY, "decoration y");
		check(expected.decorationMaxWidth == plan.decorationMaxWidth, "decoration max width");
		check(expected.decorationMaxHeight == plan.decorationMaxHeight, "decoration max height");
		check(expected.hasMarquee == plan.hasMarquee, "has marquee");
		check(expected.marqueeX == plan.marqueeX, "marquee x");
		check(expected.marqueeY == plan.marqueeY, "marquee y");
		check(expected.marqueeMaxWidth == plan.marqueeMaxWidth, "marquee max width");
		check(expected.marqueeMaxHeight == plan.marqueeMaxHeight, "marquee max height");
		check(expected.decorationPath == gameText(now, es_game_saver_decoration_path), "decoration path");
		check(expected.marqueePath == gameText(now, es_game_saver_marquee_path), "marquee path");
		check(expected.gameText == gameText(now, es_game_saver_game_text), "game text");
		check(expected.systemText == gameText(now, es_game_saver_system_text), "system text");
		check(expected.fontPath == gameText(now, es_game_saver_font_path), "font path");
	}

	void compareGameRender(const OldScreensaver::GameRenderPlan& old, const EsSaverGameRender& now)
	{
		check(old.viewportX == now.viewportX, "game render viewport x");
		check(old.viewportY == now.viewportY, "game render viewport y");
		check(old.viewportWidth == now.viewportWidth, "game render viewport width");
		check(old.viewportHeight == now.viewportHeight, "game render viewport height");
		check(old.showMarquee == now.showMarquee, "game render marquee");
		check(old.marqueeOpacity == now.marqueeOpacity, "game render marquee opacity");
		check(old.showGameLabel == now.showGameLabel, "game render game label");
		check(old.gameLabelOpacity == now.gameLabelOpacity, "game render game opacity");
		check(old.showSystemLabel == now.showSystemLabel, "game render system label");
		check(old.systemLabelOpacity == now.systemLabelOpacity, "game render system opacity");
		check(old.showDecoration == now.showDecoration, "game render decoration");
		check(old.decorationOpacity == now.decorationOpacity, "game render decoration opacity");
		check(old.showDate == now.showDate, "game render date");
		check(old.dateOpacity == now.dateOpacity, "game render date opacity");
		check(old.showTime == now.showTime, "game render time");
		check(old.timeOpacity == now.timeOpacity, "game render time opacity");
		check(old.debugRect == now.debugRect, "game render debug");
		check(old.debugColor == now.debugColor, "game render debug color");
	}

	void compareMediaPlan(const OldScreensaver::MediaPlan& old, const EsSaverMediaPlan& now)
	{
		check(old.x == now.x, "media x");
		check(old.y == now.y, "media y");
		check(old.width == now.width, "media width");
		check(old.height == now.height, "media height");
		check(old.stretch == now.stretch, "media stretch");
	}

	FakeWorld makeSystemBase(std::mt19937& gen)
	{
		FakeWorld world;
		auto below = [&gen](int limit)
		{ return static_cast<int>(gen() % static_cast<unsigned int>(limit)); };
		auto yes = [&]()
		{ return below(2) == 0; };

		static const char* const BEHAVIORS[] = { "dim", "black", "slideshow", "random video", "suspend", "other" };
		world.stringSettings["ScreenSaverBehavior"] = BEHAVIORS[below(6)];
		static const char* const FORMATS[] = { "%Y-%m-%d", "%A, %B %d", "%b %d, %Y", "%H:%M:%S", "%I:%M %p" };
		world.stringSettings["ScreenSaverDateFormat"] = FORMATS[below(5)];
		world.stringSettings["ScreenSaverTimeFormat"] = FORMATS[3 + below(2)];
		world.boolSettings["StopMusicOnScreenSaver"] = yes();
		world.boolSettings["audio.bgmusic"] = yes();
		world.boolSettings["ScreenSaverDateTime"] = yes();
		world.boolSettings["SlideshowScreenSaverCustomImageSource"] = yes();
		world.boolSettings["SlideshowScreenSaverCustomVideoSource"] = yes();
		world.boolSettings["SlideshowScreenSaverRecurse"] = yes();
		world.boolSettings["SlideshowScreenSaverVideoRecurse"] = yes();
		world.boolSettings["ScreenSaverControls"] = yes();
		world.intSettings["ScreenSaverSwapVideoTimeout"] = (below(5) * 3000);
		world.intSettings["ScreenSaverSwapImageTimeout"] = (below(5) * 2500);
		world.power = (below(4) == 0) ? 200 : (below(2) == 0 ? 3000 : 10000);
		world.canSuspend = yes();
		world.view = static_cast<OldScreensaver::Viewing>(below(3));
		world.cursor = below(5) == 0 ? 0 : 100 + below(20);
		world.currentLanguage = yes() ? "ko_KR" : "en_US";
		world.stringSettings["SlideshowScreenSaverImageFilter"] = yes() ? ".png,.jpg" : "";
		world.stringSettings["SlideshowScreenSaverVideoFilter"] = yes() ? ".mp4,.avi" : ".mkv";
		world.stringSettings["SlideshowScreenSaverImageDir"] = yes() ? "/shots" : "/custom/images";
		world.stringSettings["SlideshowScreenSaverVideoDir"] = yes() ? "/shots" : "/custom/videos";
		world.screenshot = yes() ? "/shots" : "/other/shots";

		const int systemCount = below(6);
		uint64_t nextGame = 1;
		std::vector<uint64_t> allGames;
		for (int s = 0; s < systemCount; ++s)
		{
			OldScreensaver::SystemInfo info;
			info.id = 1000 + s;
			info.isGameSystem = below(6) != 0;
			info.isCollection = below(5) == 0;
			info.hasImageViewerPlatform = below(7) == 0;
			info.hasIgnorePlatform = below(8) == 0;
			world.systemList.push_back(info);
			std::vector<uint64_t>& files = world.systemGames[info.id];
			const int fileCount = below(6);
			for (int f = 0; f < fileCount; ++f)
			{
				const uint64_t id = nextGame++;
				files.push_back(id);
				allGames.push_back(id);
				FakeGame& game = world.games[id];
				game.name = "Game " + std::to_string(id);
				game.path = "/roms/s" + std::to_string(s) + "/g" + std::to_string(id) + ".zip";
				game.systemName = "sys" + std::to_string(s);
				game.systemFullName = "System " + std::to_string(s);
				game.sourceSystemName = "source" + std::to_string(s);
				game.sourceSystemFullName = "Source System " + std::to_string(s);
				game.isRemote = yes();
				if (below(3) != 0)
				{
					game.videoPath = "/videos/v" + std::to_string(id) + ".mp4";
					if (below(5) != 0)
						world.files[game.videoPath] = "";
				}
				if (below(3) != 0)
				{
					game.imagePath = "/images/i" + std::to_string(id) + ".png";
					if (below(5) != 0)
						world.files[game.imagePath] = "";
				}
				if (below(3) == 0)
				{
					game.marqueePath = "/marquees/m" + std::to_string(id) + ".png";
					if (below(2) == 0)
						world.files[game.marqueePath] = "";
				}
			}
			if (!files.empty() && below(3) == 0)
				files.push_back(files[below(static_cast<int>(files.size()))]);   // duplicate
		}
		// A game in another system, seen twice.
		if (!allGames.empty() && !world.systemList.empty() && below(2) == 0)
			world.systemGames[world.systemList[0].id].push_back(allGames[0]);

		world.directories.insert("/shots");
		world.directories.insert("/custom/images");
		world.directories.insert("/custom/videos");
		world.files["/shots/a.png"] = "";
		world.files["/shots/b.jpg"] = "";
		world.files["/shots/c.txt"] = "";
		world.files["/shots/noext"] = "";
		world.files["/shots/sub/d.png"] = "";
		world.files["/custom/images/e.png"] = "";
		world.files["/custom/videos/f.mp4"] = "";
		world.files["/custom/videos/g.mkv"] = "";
		world.directories.insert("/shots/sub");
		world.dirContents["/shots"] = { "/shots/a.png", "/shots/b.jpg", "/shots/c.txt", "/shots/noext", "/shots/sub", "/missing.png", "/custom/images/e.png" };
		world.dirContents["/custom/images"] = { "/custom/images/e.png", "/shots/c.txt" };
		world.dirContents["/custom/videos"] = { "/custom/videos/f.mp4", "/custom/videos/g.mkv", "/custom/videos/noext" };
		return world;
	}

	void runSystemScenarios()
	{
		std::mt19937 gen(20261229);
		auto below = [&gen](int limit)
		{ return static_cast<int>(gen() % static_cast<unsigned int>(limit)); };

		for (int scenario = 0; scenario < 150; ++scenario)
		{
			FakeWorld base = makeSystemBase(gen);
			base.rng.seed(9000 + scenario);
			FakeWorld oldWorld = base;
			FakeWorld newWorld = base;
			OldScreensaver::ScreenSaver old(oldWorld);
			EsSaver* now = es_saver_new();
			EsSaverHost newHost = hostFor(newWorld);

			for (int step = 0; step < 25; ++step)
			{
				currentCase = "system scenario " + std::to_string(scenario) + " step " + std::to_string(step);
				const int operation = below(14);

				if (operation == 0 || operation == 1)
				{
					const OldScreensaver::StartResult expected = old.start();
					std::string newPath;
					const EsSaverStart actual = callStart(now, newHost, newPath);
					compareStart(expected, actual, expected.path, newPath);
					compareSaverState(old, now);
				}
				else if (operation == 2)
				{
					const OldScreensaver::StopResult expected = old.stop();
					EsSaverStop actual = {};
					es_saver_stop(now, &newHost, &actual);
					check(expected.fadingFromImage == actual.fadingFromImage, "stop fading");
					compareSaverState(old, now);
				}
				else if (operation == 3)
				{
					std::string oldPath;
					const OldScreensaver::StartResult expected = old.nextVideo();
					oldPath = expected.path;
					EsSaverStart actual = {};
					std::string newPath;
					es_saver_next_video(now, &newHost, &actual, &newPath, append);
					compareStart(expected, actual, oldPath, newPath);
					compareSaverState(old, now);
				}
				else if (operation == 4 || operation == 5)
				{
					const int delta = below(700) - 50;
					const OldScreensaver::Update expected = old.update(delta);
					EsSaverUpdate actual = {};
					std::string path;
					es_saver_update(now, delta, &newHost, &actual, &path, append);
					check(expected.hasStart == actual.hasStart, "update has start");
					check(expected.clearFading == actual.clearFading, "update clear fading");
					if (expected.hasStart)
						compareStart(expected.start, actual.start, expected.start.path, path);
					compareSaverState(old, now);
				}
				else if (operation == 6)
				{
					const int oldTimeout = old.nextUpdateTimeout();
					const int newTimeout = es_saver_next_update_timeout(now, &newHost);
					check(oldTimeout == newTimeout, "next update timeout");
				}
				else if (operation == 7)
				{
					const bool hasImage = below(2) == 0;
					const OldScreensaver::RenderPlan expected = old.renderPlan(hasImage);
					EsSaverRender actual = {};
					es_saver_render(now, &newHost, hasImage, &actual);
					compareSystemRender(expected, actual);
				}
				else if (operation == 8)
				{
					check(old.allowSleep() == es_saver_allow_sleep(now), "allow sleep");
					check((old.state != OldScreensaver::State::Inactive) == es_saver_is_active(now), "is active");
					check(static_cast<uint8_t>(old.launchDecision()) == es_saver_launch_decision(now, &newHost), "launch decision");
				}
				else if (operation == 9)
				{
					const bool video = below(2) == 0;
					const size_t oldCount = old.countGameListNodes(video);
					const uint64_t newCount = es_saver_count_game_list_nodes(now, &newHost, video);
					check(oldCount == newCount, "count game list nodes");
					compareSaverState(old, now);
				}
				else if (operation == 10)
				{
					const bool video = below(2) == 0;
					const std::string oldPath = old.pickRandomGameMedia(video);
					std::string newPath;
					es_saver_pick_random_game_media(now, &newHost, video, &newPath, append);
					check(oldPath == newPath, "pick random game media path");
					compareSaverState(old, now);
				}
				else if (operation == 11)
				{
					const bool video = below(2) == 0;
					const std::string oldPath = old.pickRandomCustomImage(video);
					std::string newPath;
					es_saver_pick_random_custom_image(now, &newHost, video, &newPath, append);
					check(oldPath == newPath, "pick random custom image path");
					compareSaverState(old, now);
				}
				else if (operation == 12)
				{
					old.resetCounts();
					es_saver_reset_counts(now);
					compareSaverState(old, now);
				}
				else
				{
					// Change settings and state in both worlds the same way.
					static const char* const BEHAVIORS[] = { "dim", "black", "slideshow", "random video", "suspend" };
					const std::string behavior = BEHAVIORS[below(5)];
					oldWorld.stringSettings["ScreenSaverBehavior"] = behavior;
					newWorld.stringSettings["ScreenSaverBehavior"] = behavior;
					const bool custom = below(2) == 0;
					oldWorld.boolSettings["SlideshowScreenSaverCustomImageSource"] = custom;
					newWorld.boolSettings["SlideshowScreenSaverCustomImageSource"] = custom;
					const bool controls = below(2) == 0;
					oldWorld.boolSettings["ScreenSaverControls"] = controls;
					newWorld.boolSettings["ScreenSaverControls"] = controls;
					const bool suspend = below(2) == 0;
					oldWorld.canSuspend = suspend;
					newWorld.canSuspend = suspend;
					const int power = below(2) == 0 ? 200 : 10000;
					oldWorld.power = power;
					newWorld.power = power;
					const OldScreensaver::Viewing viewing = static_cast<OldScreensaver::Viewing>(below(3));
					oldWorld.view = viewing;
					newWorld.view = viewing;
					const uint64_t cursor = below(4) == 0 ? 0 : 1 + below(21);
					oldWorld.cursor = cursor;
					newWorld.cursor = cursor;
					const int64_t time = 1700000000 + below(5);
					oldWorld.currentTime = time;
					newWorld.currentTime = time;
					const int swap = below(5) * 2700;
					oldWorld.intSettings["ScreenSaverSwapVideoTimeout"] = swap;
					newWorld.intSettings["ScreenSaverSwapVideoTimeout"] = swap;
					const int swapImage = below(5) * 2100;
					oldWorld.intSettings["ScreenSaverSwapImageTimeout"] = swapImage;
					newWorld.intSettings["ScreenSaverSwapImageTimeout"] = swapImage;
					compareSaverState(old, now);
				}

				compareTrace(oldWorld, newWorld);
				if (failures > 40)
					break;
			}

			es_saver_free(now);
			if (failures > 40)
				break;
		}
	}

	FakeWorld makeGameBase(std::mt19937& gen)
	{
		FakeWorld world;
		auto below = [&gen](int limit)
		{ return static_cast<int>(gen() % static_cast<unsigned int>(limit)); };
		auto yes = [&]()
		{ return below(2) == 0; };

		world.boolSettings["ScreenSaverDateTime"] = yes();
		world.boolSettings["SlideshowScreenSaverGameName"] = yes();
		world.boolSettings["ScreenSaverMarquee"] = yes();
		world.boolSettings["SlideshowScreenSaverStretch"] = yes();
		world.boolSettings["StretchVideoOnScreenSaver"] = yes();
		world.boolSettings["DebugImage"] = yes();
		world.stringSettings["ScreenSaverDecorations"] = yes() ? "systems" : (yes() ? "none" : "games");
		world.stringSettings["ScreenSaverGameInfo"] = yes() ? "never" : "start & end";
		world.stringSettings["ScreenSaverDateFormat"] = yes() ? "%Y-%m-%d" : (yes() ? "%A, %B %d" : "%b %d, %Y");
		world.stringSettings["ScreenSaverTimeFormat"] = yes() ? "%H:%M:%S" : "%I:%M %p";
		world.currentLanguage = yes() ? "ko_KR" : "en_US";
		world.intSettings["ScreenSaverSwapVideoTimeout"] = below(5) * 3000;
		world.fontPath = yes() ? "/theme/font.ttf" : "/other/font.ttf";
		world.letterBase = 1.0f + below(40) * 0.1f;
		world.letterScale = 0.4f + below(30) * 0.03f;

		const uint64_t gameId = 11 + below(3);
		world.stringSettings["ScreenSaverDecorations"] = world.stringSettings["ScreenSaverDecorations"];
		world.systemConfValues["global.bezel"] = yes() ? "default_foo" : (yes() ? "default" : "custom");

		FakeGame& game = world.games[gameId];
		game.name = "A Game";
		game.path = "/roms/game.zip";
		game.systemName = "sys";
		game.systemFullName = "The System";
		game.sourceSystemName = "src";
		game.sourceSystemFullName = "Source System";
		game.marqueePath = "/marquee.png";
		if (below(2) == 0)
			world.files[game.marqueePath] = "";

		const int setCount = below(4);
		for (int i = 0; i < setCount; ++i)
		{
			OldScreensaver::DecorationSet set;
			static const char* const NAMES[] = { "default", "default_unglazed", "default_foo", "custom", "other" };
			set.name = NAMES[below(5)];
			set.path = "/decos/" + set.name;
			if (below(2) == 0)
				world.directories.insert(set.path + "/systems");
			set.imageUrl = below(5) == 0 ? "" : (set.path + "/default.png");
			if (!set.imageUrl.empty() && below(3) != 0)
				world.files[set.imageUrl] = "image";
			const std::string infoFile = OldScreensaver::replaceAll(set.imageUrl, ".png", ".info");
			if (!set.imageUrl.empty() && below(2) == 0)
			{
				std::string info;
				const int variant = below(8);
				if (variant == 0)
					info = "not json";
				else if (variant == 1)
					info = "{\"top\":1,\"left\":2,\"bottom\":3,\"right\":4,\"width\":0,\"height\":10}";
				else if (variant == 2)
					info = "{\"top\":1,\"left\":2,\"bottom\":3,\"right\":4,\"width\":200,\"height\":100.5}";
				else
				{
					std::ostringstream out;
					out << "{\"top\":" << below(20) << ",\"left\":" << below(20)
					    << ",\"bottom\":" << below(20) << ",\"right\":" << below(20)
					    << ",\"width\":" << (1 + below(800)) << ",\"height\":" << (1 + below(600)) << "}";
					info = out.str();
				}
				world.files[infoFile] = info;
			}
			world.decorations[gameId].push_back(set);
		}
		return world;
	}

	void runGameScenarios()
	{
		std::mt19937 gen(987654321);
		auto below = [&gen](int limit)
		{ return static_cast<int>(gen() % static_cast<unsigned int>(limit)); };

		for (int scenario = 0; scenario < 180; ++scenario)
		{
			FakeWorld base = makeGameBase(gen);
			base.rng.seed(4000 + scenario);
			FakeWorld oldWorld = base;
			FakeWorld newWorld = base;
			const int width = 640 + below(3) * 300;
			const int height = 480 + below(3) * 240;
			const float proportion = 1.0f + below(3) * 0.25f;
			const bool vertical = below(4) == 0;
			EsSaverHost newHost = hostFor(newWorld);
			OldScreensaver::GameSaver old(oldWorld, width, height);
			EsSaverGamePlan plan = {};
			EsGameSaver* now = es_game_saver_new(&newHost, screenFor(width, height, proportion, vertical), &plan);
			compareGamePlan(old, now, plan);
			compareTrace(oldWorld, newWorld);

			for (int step = 0; step < 25; ++step)
			{
				currentCase = "game scenario " + std::to_string(scenario) + " step " + std::to_string(step);
				const int operation = below(12);
				if (operation == 0 || operation == 1)
				{
					const uint64_t game = below(4) == 0 ? 0 : (11 + below(3));
					old.setGame(game, width, height, proportion, vertical);
					es_game_saver_set_game(now, &newHost, game, screenFor(width, height, proportion, vertical), &plan);
					compareGamePlan(old, now, plan);
				}
				else if (operation == 2)
				{
					const uint8_t opacity = static_cast<uint8_t>(below(256));
					old.opacity = opacity;
					es_game_saver_set_opacity(now, opacity);
					check(old.opacity == es_game_saver_opacity(now), "game opacity");
				}
				else if (operation == 3 || operation == 4)
				{
					const int delta = below(1500) - 100;
					std::string oldDate, oldTime;
					const bool oldChanged = old.update(delta, oldDate, oldTime);
					std::string newDate, newTime;
					const bool newChanged = es_game_saver_update(now, delta, &newHost, &newDate, append, &newTime, append);
					check(oldChanged == newChanged, "game update changed");
					check(oldDate == newDate, "game update date");
					check(oldTime == newTime, "game update time");
				}
				else if (operation == 5 || operation == 6)
				{
					const int delta = below(500) - 50;
					const bool hasVideo = below(2) == 0;
					std::string oldDate, oldTime;
					const bool oldChanged = old.videoUpdate(delta, hasVideo, oldDate, oldTime);
					std::string newDate, newTime;
					const bool newChanged = es_game_saver_video_update(now, delta, hasVideo, &newHost, &newDate, append, &newTime, append);
					check(oldChanged == newChanged, "video update changed");
					check(oldDate == newDate, "video update date");
					check(oldTime == newTime, "video update time");
					check(old.videoTime == es_game_saver_video_time(now), "video time");
					check(old.videoFade == es_game_saver_video_fade(now), "video fade");
				}
				else if (operation == 7)
				{
					const OldScreensaver::MediaPlan expected = old.imageSet();
					EsSaverMediaPlan actual = {};
					es_game_saver_image_set(now, &newHost, &actual);
					compareMediaPlan(expected, actual);
				}
				else if (operation == 8)
				{
					const OldScreensaver::MediaPlan expected = old.videoSet();
					EsSaverMediaPlan actual = {};
					es_game_saver_video_set(now, &newHost, &actual);
					compareMediaPlan(expected, actual);
					check(old.videoTime == es_game_saver_video_time(now), "video set time");
					check(old.videoFade == es_game_saver_video_fade(now), "video set fade");
				}
				else if (operation == 9)
				{
					const OldScreensaver::GameRenderPlan expected = old.render();
					EsSaverGameRender actual = {};
					es_game_saver_render(now, &newHost, &actual);
					compareGameRender(expected, actual);
				}
				else if (operation == 10)
				{
					const OldScreensaver::GameRenderPlan expected = old.videoRender();
					EsSaverGameRender actual = {};
					es_game_saver_video_render(now, &newHost, &actual);
					compareGameRender(expected, actual);
				}
				else
				{
					// Change settings the same way in both worlds.
					const bool dateTime = below(2) == 0;
					oldWorld.boolSettings["ScreenSaverDateTime"] = dateTime;
					newWorld.boolSettings["ScreenSaverDateTime"] = dateTime;
					const bool stretch = below(2) == 0;
					oldWorld.boolSettings["SlideshowScreenSaverStretch"] = stretch;
					newWorld.boolSettings["SlideshowScreenSaverStretch"] = stretch;
					const bool stretchVideo = below(2) == 0;
					oldWorld.boolSettings["StretchVideoOnScreenSaver"] = stretchVideo;
					newWorld.boolSettings["StretchVideoOnScreenSaver"] = stretchVideo;
					const bool debug = below(2) == 0;
					oldWorld.boolSettings["DebugImage"] = debug;
					newWorld.boolSettings["DebugImage"] = debug;
					const int variant = below(3);
					const std::string info = variant == 0 ? "never" : (variant == 1 ? "start & end" : "always");
					oldWorld.stringSettings["ScreenSaverGameInfo"] = info;
					newWorld.stringSettings["ScreenSaverGameInfo"] = info;
					const int deco = below(3);
					const std::string decos = deco == 0 ? "systems" : (deco == 1 ? "none" : "games");
					oldWorld.stringSettings["ScreenSaverDecorations"] = decos;
					newWorld.stringSettings["ScreenSaverDecorations"] = decos;
					const int64_t time = 1700000000 + below(8);
					oldWorld.currentTime = time;
					newWorld.currentTime = time;
					const int swap = below(5) * 2500;
					oldWorld.intSettings["ScreenSaverSwapVideoTimeout"] = swap;
					newWorld.intSettings["ScreenSaverSwapVideoTimeout"] = swap;
					const bool korean = below(2) == 0;
					oldWorld.currentLanguage = korean ? "ko_KR" : "en_US";
					newWorld.currentLanguage = oldWorld.currentLanguage;
					const int format = below(3);
					const std::string dateFormat = format == 0 ? "%Y-%m-%d" : (format == 1 ? "%A, %B %d" : "%b %d, %Y");
					oldWorld.stringSettings["ScreenSaverDateFormat"] = dateFormat;
					newWorld.stringSettings["ScreenSaverDateFormat"] = dateFormat;
				}

				compareTrace(oldWorld, newWorld);
				if (failures > 40)
					break;
			}

			es_game_saver_free(now);
			if (failures > 40)
				break;
		}
	}
}   // namespace

int main()
{
	runSystemScenarios();
	runGameScenarios();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
