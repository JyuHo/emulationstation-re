// The files of the RomM saves: a save that cannot be read is not sent, and the old one stays when a
// downloaded one cannot take its place. Built with -DES_TESTS=ON, run with ctest.

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "romm/RommSaveLayout.h"
#include "romm/RommSaveLayoutInternal.h"

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/resource.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = true;
bool Settings::_ClockMode12 = false;
bool Log::mEnabled = false;
LogLevel Log::mReportingLevel = LogError;
Log::Log(LogLevel level)
    : mLevel(level) {}
Log::~Log() = default;
std::ostringstream& Log::stream()
{
	static std::ostringstream none;
	return none;
}

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

std::vector<std::pair<std::string, std::string>> Romm::detail::saveMembers(const SaveLayout& layout, const LocalSaveUnit& unit)
{
	const fs::path root = layout.saveIsFolder ? fs::path(layout.saveDir) / layout.saveStem : fs::path(layout.saveDir);
	std::vector<std::pair<std::string, std::string>> members;
	for (const auto& file : unit.saveFiles)
		members.emplace_back(fs::path(file).lexically_relative(root).string(), file);
	return members;
}

namespace
{
	using Romm::RommSaveLayout;

	int failures = 0;

	void check(int line, bool result, const char* text)
	{
		if (!result)
		{
			++failures;
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, line, text);
		}
	}

#define CHECK(x) check(__LINE__, (x), #x)

	void write(const fs::path& path, const std::string& text)
	{
		fs::create_directories(path.parent_path());
		std::ofstream(path, std::ios::binary) << text;
	}

	std::string read(const fs::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	Romm::SaveLayout layoutOf(const fs::path& folder, const std::string& game, bool isFolder)
	{
		Romm::SaveLayout layout;
		layout.saveDir = folder.string();
		layout.saveStem = game;
		layout.saveIsFolder = isFolder;
		if (!isFolder)
			layout.saveExtensions = { ".srm", ".rtc" };
		return layout;
	}

	Romm::LocalSaveUnit unitOf(const std::vector<fs::path>& files)
	{
		Romm::LocalSaveUnit unit;
		for (const auto& file : files)
			unit.saveFiles.push_back(file.string());
		return unit;
	}

	void testPack(const fs::path& root)
	{
		const auto layout = layoutOf(root, "Game", false);
		std::string bytes;
		write(root / "Game.srm", std::string("a\0b", 3));
		write(root / "Game.rtc", "clock");
		CHECK(RommSaveLayout::packSave(layout, unitOf({ root / "Game.srm" }), bytes) && bytes == std::string("a\0b", 3));
		CHECK(RommSaveLayout::packSave(layout, unitOf({ root / "Game.srm", root / "Game.rtc" }), bytes) && bytes.size() > 8);

		// missing, or that cannot be read (a folder here)
		fs::create_directories(root / "folder.srm");
		for (const char* unreadable : { "none.srm", "folder.srm" })
		{
			CHECK(!RommSaveLayout::packSave(layout, unitOf({ root / unreadable }), bytes));
			CHECK(!RommSaveLayout::packSave(layout, unitOf({ root / "Game.srm", root / unreadable }), bytes));
		}

		// an empty file is a part of a save like another
		write(root / "Folder/empty", "");
		write(root / "Folder/nvram", "n");
		CHECK(RommSaveLayout::packSave(layoutOf(root, "Folder", true), unitOf({ root / "Folder/empty", root / "Folder/nvram" }), bytes));
	}

	void testPlaceFile(const fs::path& root)
	{
		const auto layout = layoutOf(root, "Game", false);
		const fs::path part = root / ".Game.romm-part";
		write(root / "Game.srm", "old");
		write(part, "new");
		CHECK(RommSaveLayout::placeSave(layout, part.string(), "SINGLE", "server.srm") && read(root / "Game.srm") == "new");
		CHECK(!RommSaveLayout::placeSave(layout, part.string(), "SINGLE", "server.srm") && read(root / "Game.srm") == "new");

		// it cannot be renamed: it is on another disk, as /proc always is
		CHECK(!RommSaveLayout::placeSave(layout, "/proc/version", "SINGLE", "server.srm") && read(root / "Game.srm") == "new");
	}

	// Sends the save of a game, and puts it in the place of another one
	bool send(const fs::path& from, const fs::path& to, const std::string& game, bool isFolder, const std::vector<std::string>& names)
	{
		std::vector<fs::path> files;
		files.reserve(names.size());
		for (const auto& name : names)
			files.push_back(from / name);

		std::string bytes;
		if (!RommSaveLayout::packSave(layoutOf(from, game, isFolder), unitOf(files), bytes))
			return false;

		write(to / "save.zip", bytes);
		return RommSaveLayout::placeSave(layoutOf(to, game, isFolder), (to / "save.zip").string(), isFolder ? "FOLDER" : "MULTI", "save.zip");
	}

	void testPlaceArchive(const fs::path& root)
	{
		// two points in a name are not the folder above
		for (const std::string game : { "Game", "Game...", "..Game" })
		{
			write(root / "a" / (game + ".srm"), "save");
			write(root / "a" / (game + ".rtc"), "clock");
			CHECK(send(root / "a", root / "b", game, false, { game + ".srm", game + ".rtc" }));
			CHECK(read(root / "b" / (game + ".srm")) == "save" && read(root / "b" / (game + ".rtc")) == "clock");

			write(root / "a" / game / "sub.." / "nv...", "nvram");
			CHECK(send(root / "a", root / "b", game, true, { game + "/sub../nv..." }));
			CHECK(read(root / "b" / game / "sub.." / "nv...") == "nvram");
		}

		// never outside of the folder
		write(root / "a/outside", "bad");
		CHECK(send(root / "a", root / "c/d", "Game", true, { "outside" }));
		CHECK(!fs::exists(root / "c/d/outside") && !fs::exists(root / "c/outside"));

		// a full disk: the old save stays, and nothing else
		write(root / "a/Game.srm", std::string(100000, 'x'));
		write(root / "a/Game.rtc", "clock");
		std::string bytes;
		CHECK(RommSaveLayout::packSave(layoutOf(root / "a", "Game", false), unitOf({ root / "a/Game.srm", root / "a/Game.rtc" }), bytes));
		write(root / "save.zip", bytes);

		rlimit old{};
		getrlimit(RLIMIT_FSIZE, &old);
		std::signal(SIGXFSZ, SIG_IGN);
		const rlimit small{ 1000, old.rlim_max };
		setrlimit(RLIMIT_FSIZE, &small);
		CHECK(!RommSaveLayout::placeSave(layoutOf(root / "b", "Game", false), (root / "save.zip").string(), "MULTI", "save.zip"));
		setrlimit(RLIMIT_FSIZE, &old);
		CHECK(read(root / "b/Game.srm") == "save" && !fs::exists(root / "b/Game.srm.romm-part"));
	}
}   // namespace

int main()
{
	const fs::path root = fs::temp_directory_path() / ("es-romm-save-tests-" + std::to_string(getpid()));
	testPack(root / "pack");
	testPlaceFile(root / "file");
	testPlaceArchive(root / "archive");
	fs::remove_all(root);

	if (failures == 0)
		std::puts("all tests passed");

	return failures == 0 ? 0 : 1;
}
