// Installs the same bezels with the old code (reference/OldBezelProject.h) and with the new one, in two folders: the
// addresses that are asked, the texts and the files must be the same. Built with -DES_TESTS=ON, run with ctest.

#include "Log.h"
#include "Settings.h"
#include "es_rust_bezels.h"
#include "reference/OldBezelProject.h"
#include "utils/RustTexts.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <random>
#include <sstream>
#include <tuple>

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = false;
bool Settings::_ClockMode12 = false;
LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;
Log::Log(LogLevel level)
    : mLevel(level) {}
Log::~Log() = default;
void Log::flush() {}
std::ostringstream& Log::stream()
{
	static std::ostringstream stream;
	return stream;
}

namespace fs = std::filesystem;
using Utils::RustText::text;
using Utils::RustText::view;
using Utils::RustText::views;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& what)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, what.c_str());
	}

#define CHECK(x, what) check((x), #x, __LINE__, (what))

	std::mt19937_64 generator(20261227);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	bool oneIn(size_t count)
	{
		return generator() % count == 0;
	}

	const std::string SITE = "https://updates.batocera.org/";
	const std::string GITHUB = "https://github.com/tbp/";
	// The MD5 of "one" and of "two"
	const std::string ONE = "f97c5d29941bfb1b2fdab0874906ab82";
	const std::string TWO = "b8a9f715dbb64fd5c56e7783c6820a61";

	void write(const fs::path& file, const std::string& content)
	{
		fs::create_directories(file.parent_path());
		std::ofstream(file, std::ios::binary) << content;
	}

	std::string randomPicture()
	{
		return pick({ "Wild Guns (USA).png", "Wild Guns (Japan).png", "Mario.png", "Zelda, The (Europe).png", "a&b é.png", "Sonic.PNG", "bad.jpg", "../x.png" });
	}

	std::string randomSystems()
	{
		std::string list;
		for (const char* name : { "snes", "nes", "fbneo", "snes" })
			if (!oneIn(4))
				list += std::string(name) + " " + GITHUB + name + "/ " + pick({ "SNES", "ArcadeBezels" }) + pick({ "", " S.png", " S.cfg" }) + "\n";
		return oneIn(15) ? "" : list;
	}

	std::string randomIndex()
	{
		std::string list;
		for (size_t count = generator() % 9; count > 0; --count)
			list += pick({ ONE.c_str(), TWO.c_str(), "bad" }) + " " + randomPicture() + "\n";
		return list;
	}

	// What the sites have
	void fill(FakeWeb& web)
	{
		web.answers.clear();
		web.asked.clear();
		if (!oneIn(8))
			web.answers[SITE + "tbp_systems.txt"] = randomSystems();
		for (const char* name : { "snes", "nes", "fbneo" })
		{
			if (!oneIn(8))
				web.answers[SITE + "thebezelproject/tbp_" + name + ".txt"] = randomIndex();
			const std::string start = GITHUB + name + "/raw/master/retroarch/overlay/";
			if (!oneIn(3))
				web.answers[start + "S.png"] = "system";
			for (const char* folder : { "GameBezels/SNES/", "ArcadeBezels/" })
				for (const char* file : { "Wild%20Guns%20%28USA%29.png", "Wild%20Guns%20%28Japan%29.png", "Mario.png", "Zelda%2C%20The%20%28Europe%29.png", "a%26b%20%C3%A9.png", "Sonic.PNG" })
					if (!oneIn(6))
						web.answers[start + folder + file] = pick({ "one", "two" });
		}
	}

	void makeGames(const fs::path& folder)
	{
		fs::remove_all(folder);
		fs::create_directories(folder);
		for (size_t count = generator() % 9; count > 0; --count)
			write(folder / pick({ "", "", "sub", ".hidden", "images" }) / (pick({ "Wild Guns (Europe)", "Wild Guns", "Mario [!]", "zelda, the", "A&B é", "sonic", "other", "_mario" }) + pick({ ".sfc", ".SFC", ".zip", ".png", ".txt" })), "game");
	}

	// What was there before
	void makePlace(const fs::path& place, const old_bezelproject::Installer& installer, uint64_t seed)
	{
		fs::remove_all(place);
		std::mt19937_64 same(seed);
		const auto sometimes = [&same]
		{ return same() % 5 == 0; };
		if (sometimes())
			write(installer.own + "/tbp_systems.txt", "snes " + GITHUB + "snes SNES S.png\n");
		if (sometimes())
			write(installer.cache + "/tbp_systems.txt", "\xEF\xBB\xBFsnes " + GITHUB + "snes SNES\n");
		if (sometimes())
			write(installer.cache + "/tbp_snes.txt", ONE + " Mario.png\n");
		if (sometimes())
			write(installer.set + "/games/snes/Mario [!].png", same() % 2 ? "one" : "two");
		if (sometimes())
			write(installer.set + "/games/snes/Wild Guns.png.part", "x");
		if (sometimes())
			write(installer.set + "/systems/snes.png", "mine");
		if (sometimes())
			write(installer.set + "/games/nes", "a file in place of the folder");
	}

	std::string tree(const fs::path& place)
	{
		std::set<std::string> lines;
		if (fs::exists(place))
			for (const auto& entry : fs::recursive_directory_iterator(place))
			{
				std::ifstream file(entry.path(), std::ios::binary);
				lines.insert(entry.path().lexically_relative(place).string() + (entry.is_directory() ? "/" : " " + std::string(std::istreambuf_iterator<char>(file), {})));
			}
		std::string result;
		for (const auto& line : lines)
			result += line + "\n";
		return result;
	}

	std::string join(const std::vector<std::string>& lines, const std::string& place)
	{
		std::string result;
		for (const auto& line : lines)
			result += Utils::String::replace(line, place, "") + "\n";
		return result;
	}

	void setError(void* out, EsRowLabel label, EsText rest) noexcept
	{
		*static_cast<std::string*>(out) = text(label.text) + text(rest);
	}

	void addText(void* out, EsRowLabel label, EsText rest) noexcept
	{
		static_cast<std::vector<std::string>*>(out)->push_back(text(label.text) + text(rest));
	}

	struct Outcome
	{
		std::string systems;
		std::string message;
		int status = 0;
		std::vector<std::string> texts;
		std::string installed;   // the files after the installation
		std::string removal;
	};

	Outcome runOld(old_bezelproject::Installer& installer, const fs::path& place, const std::set<std::string>& known, const std::string& name, const old_bezelproject::Games* games)
	{
		Outcome outcome;
		std::string error;
		for (const auto& entry : installer.list(known, &error))
			outcome.systems += entry.system.name + "|" + entry.system.repository + "|" + (entry.installed ? "1" : "0") + "\n";
		outcome.systems += error;
		std::tie(outcome.message, outcome.status) = installer.install(name, games, [&outcome](const std::string& line)
		    { outcome.texts.push_back(line); });
		outcome.installed = tree(place);
		const auto [message, status] = installer.remove(name);
		outcome.removal = message + "|" + std::to_string(status);
		return outcome;
	}

	Outcome runNew(FakeWeb& requests, const old_bezelproject::Installer& place, const fs::path& folder, const std::set<std::string>& known, const std::string& name, const old_bezelproject::Games* games)
	{
		Outcome outcome;
		std::string error;
		const EsWeb web = requests.web();
		const EsBezelFolders folders = { view(place.own), view(place.cache), view(place.set), false };
		const auto names = views(known);
		const EsBezelTell listError = { &error, setError };
		const auto add = [](void* out, const EsBezelSystem* system) noexcept
		{ *static_cast<std::string*>(out) += text(system->name) + "|" + text(system->repository) + "|" + (system->isInstalled ? "1" : "0") + "\n"; };
		es_bezels_list(&web, &folders, { names.data(), names.size() }, &outcome.systems, add, &listError);
		outcome.systems += error;

		const old_bezelproject::Games given = games != nullptr ? *games : old_bezelproject::Games();
		const auto extensions = views(given.extensions);
		const EsBezelGames data = { view(given.folder), { extensions.data(), extensions.size() } };
		const EsBezelTell shown = { &outcome.texts, addText };
		const EsBezelTell installError = { &outcome.message, setError };
		const int count = es_bezels_install(&web, &folders, view(name), games != nullptr ? &data : nullptr, &shown, &installError);
		outcome.status = count < 0 ? 1 : 0;
		if (count >= 0)
			outcome.message = std::to_string(count);
		outcome.installed = tree(folder);

		std::string message;
		const EsBezelTell removeError = { &message, setError };
		const bool isRemoved = es_bezels_remove(&web, &folders, view(name), &removeError);
		outcome.removal = message + "|" + (isRemoved ? "0" : "1");
		return outcome;
	}

	size_t compare(const fs::path& base)
	{
		FakeWeb web;
		fill(web);
		makeGames(base / "games");
		old_bezelproject::Installer oldInstaller(web, (base / "old").string());
		const old_bezelproject::Installer newInstaller(web, (base / "new").string());
		const uint64_t seed = generator();
		makePlace(base / "old", oldInstaller, seed);
		makePlace(base / "new", newInstaller, seed);

		const std::string name = pick({ "snes", "snes", "snes", "nes", "fbneo", "none", "..", "" });
		const std::set<std::string> known = { "snes", oneIn(2) ? "nes" : "gb" };
		old_bezelproject::Games games{ (base / "games").string(), {} };
		if (!oneIn(5))
			games.extensions = { ".sfc", ".zip" };
		const old_bezelproject::Games* given = oneIn(10) ? nullptr : &games;

		const Outcome old = runOld(oldInstaller, base / "old", known, name, given);
		const std::string oldAsked = join(web.asked, (base / "old").string());
		web.asked.clear();
		const Outcome now = runNew(web, newInstaller, base / "new", known, name, given);
		const std::string nowAsked = join(web.asked, (base / "new").string());

		CHECK(now.systems == old.systems, now.systems + "\n<> " + old.systems);
		CHECK(now.message == old.message && now.status == old.status, name + ": " + now.message + " <> " + old.message);
		CHECK(now.texts == old.texts, join(now.texts, "?") + "<> " + join(old.texts, "?"));
		CHECK(nowAsked == oldAsked, nowAsked + "\n<> " + oldAsked);
		CHECK(now.installed == old.installed, now.installed + "\n<> " + old.installed);
		CHECK(now.removal == old.removal, now.removal + " <> " + old.removal);
		CHECK(tree(base / "new") == tree(base / "old"), "after the removal of " + name);
		return old.status == 0 ? old.texts.size() : 0;
	}
}   // namespace

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-bezels-XXXXXX").string();
	const fs::path base = mkdtemp(pattern.data());
	size_t installed = 0;
	for (int i = 0; i < 5000; ++i)
		installed += compare(base);
	fs::remove_all(base);
	CHECK(installed > 1000, "too few bezels: " + std::to_string(installed));
	if (failures == 0)
		std::printf("%zu texts of installations, all tests passed\n", installed);
	return failures == 0 ? 0 : 1;
}
