// Compares the reading of the emulator catalog, of the releases and of the keyboard files with the code they had on
// rapidjson (reference/), on made-up files. Built with -DES_TESTS=ON, run with ctest.

#include "FakeWeb.h"
#include "Log.h"
#include "catalog/ParseCatalog.h"
#include "es_rust.h"
#include "reference/OldCatalog.h"
#include "reference/OldKeys.h"
#include "reference/OldKeyboard.h"
#include "reference/OldRelease.h"
#include "updates/Release.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

#include <cstdio>
#include <initializer_list>
#include <list>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

// What the tested code needs from the rest of ES: the only file is a text
LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;
Log::Log(LogLevel level)
    : mLevel(level) {}
Log::~Log() = default;

std::ostringstream& Log::stream()
{
	static std::ostringstream stream;
	return stream;
}

static std::string onlyFile;

namespace Utils::FileSystem
{
	bool exists(const std::string&, bool)
	{
		return true;
	}

	bool isDirectory(const std::string&)
	{
		return true;
	}

	bool createDirectory(const std::string&)
	{
		return true;
	}

	bool removeFile(const std::string&)
	{
		return true;
	}

	std::string getParent(const std::string&)
	{
		return "";
	}

	std::string readAllText(const std::string&)
	{
		return onlyFile;
	}

	void writeAllText(const std::string&, const std::string& text)
	{
		onlyFile = text;
	}
}   // namespace Utils::FileSystem

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	bool oneIn(size_t count)
	{
		return generator() % count == 0;
	}

	// Half of the answers have wrong parts
	bool hasErrors = false;

	// The value of a field: a right one most of the time
	std::string field(const char* name, const std::string& value)
	{
		if (hasErrors && oneIn(25))
			return "";
		return std::string("\"") + name + "\":" + (hasErrors && oneIn(40) ? pick({ "null", "7", "\"x\"", "[]", "{}", "[null]", "[{}]", "true", "-1", "1.5", "500000" }) : value) + ",";
	}

	std::string object(std::string fields)
	{
		return "{" + fields + "\"end\":0}";
	}

	std::string quoted(const std::string& text)
	{
		return "\"" + text + "\"";
	}

	template <typename Item>
	std::string list(size_t most, const Item& item)
	{
		std::string text;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			text += (text.empty() ? "" : ",") + item();
		return "[" + text + "]";
	}

	std::string damaged(std::string text)
	{
		if (hasErrors && oneIn(30))
			text.erase(generator() % text.size(), 1);
		return text;
	}

	std::string id()
	{
		return quoted(pick({ "duckstation", "melonDS", "Xemu", "pcsx2", "../bad", "", ".hidden", "a b", "org.libretro.RetroArch" }));
	}

	std::string text()
	{
		return pick({ "\"Name\"", "\"name\"", "\"\"", "\"\\u00e9\\n\"", "null", "3" });
	}

	std::string url()
	{
		return quoted(pick({ "https://example.com/a", "http://example.com/a", "logos/a.svg", "../a.svg", "" }));
	}

	std::string names()
	{
		return list(3, []
		    { return pick({ "\"psx\"", "\"ps2\"", "\"-x\"", "4" }); });
	}

	std::string checksum()
	{
		return quoted(oneIn(6) ? "abc" : std::string(64, oneIn(8) ? 'G' : 'a'));
	}

	std::string randomBuild()
	{
		return object(field("type", pick({ "\"appimage\"", "\"archive\"", "\"flatpak\"", "\"later\"" })) + field("url", oneIn(8) ? url() : "\"https://example.com/b\"") + field("version", quoted(pick({ "1.0", "v2", "" }))) + field("sha256", checksum()) +
		    field("size", pick({ "123", "0", "-1", "9000000000", "1.5" })) + (oneIn(3) ? "" : field("exec", "\"bin/a\"")) + (oneIn(3) ? "" : field("ref", id())) + (oneIn(2) ? "" : field("remote", id())));
	}

	std::string randomCatalog()
	{
		const std::string emulators = list(5, []
		    { return object(field("id", id()) + field("name", text()) + field("description", text()) + field("homepage", url()) + field("license", text()) + field("logo", url()) + field("systems", names()) + field("binaries", names()) + field("builds", object(field("x86_64", list(3, randomBuild)) + field("aarch64", "[]")))); });
		const std::string cores = list(5, []
		    { return object(field("id", id()) + field("name", text()) + field("description", text()) + field("systems", names()) + field("builds", object(field(oneIn(5) ? "aarch64" : "x86_64", object(field("url", url()) + field("version", text())))))); });
		return damaged(object(field("format", oneIn(20) ? "2" : "1") + field("standalone", emulators) + field("cores", object(field("info", url()) + field("items", cores)))));
	}

	std::string randomInstalled()
	{
		std::string items;
		for (size_t count = generator() % 4; count > 0; --count)
			items += id() + ":" + object(field("type", text()) + field("version", text()) + field("path", text()) + field("ref", text()) + field("command", names())) + ",";
		return damaged(object(field("format", "1") + field("emulators", "{" + items + "\"last\":{}}") + field("cores", oneIn(2) ? "{}" : "{" + items + "\"last\":{\"type\":\"core\"}}")));
	}

	std::string randomRelease()
	{
		std::string packages;
		for (const char* name : { "arch-x86_64", "debian-amd64", "debian-arm64" })
			packages += field(name, object(field("file", quoted(pick({ "es.pkg", "es.deb", "../es.deb", "" }))) + field("sha256", checksum()) + field("size", pick({ "12", "-1", "1.5", "9000000000" }))));
		return damaged(object(field("format", oneIn(20) ? "2" : "1") + field("version", quoted(pick({ "1.2.0", "v1.3", "next", "" }))) + field("tag", text()) + field("date", text()) + field("url", url()) + field("packages", object(packages))));
	}

	std::string oneOrMore(std::initializer_list<const char*> texts)
	{
		const auto one = [&texts]
		{ return pick(texts); };
		return oneIn(2) ? one() : list(3, one);
	}

	std::string randomKeyboard()
	{
		std::string players;
		for (const char* player : { "actions_player1", "actions_player2", "actions_player4" })
			players += field(player, list(4, []
			                             { return object((oneIn(8) ? "" : field("type", pick({ "\"key\"", "\"mouse\"", "\"exec\"", "\"key\"" }))) + (oneIn(3) ? field("mode", "\"sequence\"") : "") + (oneIn(3) ? field("description", text()) : "") + field("trigger", oneOrMore({ "\"a\"", "\"hotkey\"", "\"start\"", "\"joystick1\"", "\"wrong\"" })) + (oneIn(8) ? "" : field("target", oneOrMore({ "\"KEY_A\"", "\"KEY_LEFTCTRL\"", "\"KEY_LEFTALT\"", "\"KEY_ESC\"", "\"run \\\"x\\\"\"" })))); }));
		return damaged(object(players));
	}

	template <typename Catalog>
	std::string describe(const std::optional<Catalog>& catalog)
	{
		if (!catalog)
			return "none";
		std::string result = catalog->coreInfoUrl;
		const auto add = [&result](std::initializer_list<std::string> texts)
		{
			for (const std::string& item : texts)
				result += "|" + item;
		};
		for (const auto& item : catalog->emulators)
		{
			add({ item.id, item.name, item.description, item.homepage, item.license, item.logo });
			for (const auto& name : item.systems)
				add({ name });
			for (const auto& name : item.binaries)
				add({ name });
			for (const auto& build : item.builds)
				add({ std::to_string(static_cast<int>(build.type)), build.url, build.version, build.sha256, std::to_string(build.size), build.exec, build.ref, build.remote });
		}
		for (const auto& item : catalog->cores)
		{
			add({ item.id, item.name, item.description, item.url, item.version });
			for (const auto& name : item.systems)
				add({ name });
		}
		return result;
	}

	template <typename Release>
	std::string describeRelease(const std::optional<Release>& release)
	{
		if (!release)
			return "none";
		std::string result = release->version + "|" + release->tag + "|" + release->date + "|" + release->url;
		for (const auto& [name, package] : release->packages)
			result += "|" + name + "|" + package.file + "|" + package.sha256 + "|" + std::to_string(package.size);
		return result;
	}

	struct Counts
	{
		size_t catalogs = 0;
		size_t releases = 0;
		size_t lists = 0;
		size_t keyboards = 0;
		size_t players = 0;
		size_t stopped = 0;
	};

	template <typename Compare>
	void countStops(Counts& counts, const Compare& compare)
	{
		try
		{
			compare();
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}

	// What ES reads in installed.json, written again in the order of the identifiers
	std::string writtenAgain(const std::string& json)
	{
		using Utils::RustText::view;
		catalog::Installed installed;
		const auto add = [](void* out, const EsInstalledItem* item) noexcept
		{
			using Utils::RustText::text;
			auto& installed = *static_cast<catalog::Installed*>(out);
			(item->isCore ? installed.cores : installed.emulators)[text(item->id)] = { text(item->kind), text(item->version), text(item->path), Utils::RustText::texts(item->command), text(item->reference) };
		};
		es_installed_read(view(json), &installed, add);

		std::vector<EsInstalledItem> items;
		std::list<std::vector<EsText>> commands;   // the items point to them
		for (const auto* list : { &installed.emulators, &installed.cores })
			for (const auto& [id, item] : *list)
			{
				const std::vector<EsText>& command = commands.emplace_back(Utils::RustText::views(item.command));
				items.push_back({ list == &installed.cores, view(id), view(item.type), view(item.version), view(item.path), view(item.ref), { command.data(), command.size() } });
			}
		std::string written;
		es_installed_write({ items.data(), items.size() }, &written, Utils::RustText::append);
		return written;
	}

	void compareCatalog(Counts& counts)
	{
		const std::string json = randomCatalog();
		std::string error;
		std::string oldError;
		const auto catalog = catalog::parseCatalog(json, "x86_64", "https://example.com/catalog.json", &error);
		counts.catalogs += catalog && !catalog->emulators.empty() ? 1 : 0;
		countStops(counts, [&]
		    { CHECK(describe(catalog) == describe(old_catalog::parseCatalog(json, "x86_64", "https://example.com/catalog.json", &oldError)) && error == oldError, json); });

		const std::string installed = randomInstalled();
		const std::string written = writtenAgain(installed);
		countStops(counts, [&]
		    { CHECK(written == old_catalog::Installed::parse(installed).toJson(), installed + written); });
	}

	void compareRelease(Counts& counts)
	{
		const std::string json = randomRelease();
		std::string error;
		std::string oldError;
		FakeWeb web;
		web.answers["https://github.com/a/es/releases/latest/download/latest.json"] = json;
		const auto release = selfupdate::findRelease(web.web(), "https://github.com/a/es/releases", false, &error);
		counts.releases += release && !release->packages.empty() ? 1 : 0;
		countStops(counts, [&]
		    { CHECK(describeRelease(release) == describeRelease(old_selfupdate::parseRelease(json, &oldError)) && error == oldError, json); });
	}

	std::string randomVersion()
	{
		std::string version = pick({ "", "", "v", "V", "x" });
		for (size_t count = generator() % 4; count > 0; --count)
			version += pick({ "0", "1", "2", "10", "007" }) + (count > 1 ? "." : "");
		return version + pick({ "", "", "-rc1", "-rc2", "+rc1", "~beta", ".", "-", "-3-gabcdef0", "-12-g12", "-3-gabcdef0-dirty", "-3-g", "-3-gABC", "-dev", "--1", "-beta.2", "-beta.10", "-beta.02", "-beta", "-alpha.2-5-gabcdef0" });
	}

	void compareVersion()
	{
		const std::string a = randomVersion();
		const std::string b = randomVersion();
		CHECK(selfupdate::compareVersions(a, b) == old_selfupdate::compareVersions(a, b), a + " " + b);
	}

	void compareNewest(Counts& counts)
	{
		const std::string json = damaged(list(4, []
		    { return oneIn(20) ? std::string("5") : object(field("name", text()) + field("tag_name", oneIn(20) ? text() : quoted((oneIn(8) ? "" : "v") + randomVersion()))); }));
		const std::string old = old_selfupdate::newestTag(json);
		FakeWeb web;
		web.answers["https://api.github.com/repos/a/es/releases?per_page=100"] = json;
		selfupdate::findRelease(web.web(), "https://github.com/a/es/releases", true);
		const std::string asked = web.asked.size() < 2 ? "" : web.asked[1];
		CHECK(asked == (old.empty() ? "" : "https://github.com/a/es/releases/download/" + old + "/latest.json"), json);
		counts.lists += old.empty() ? 0 : 1;
	}

	void compareKeyboard(Counts& counts)
	{
		const std::string json = randomKeyboard();
		onlyFile = json;
		KeyMappingFile keyboard = KeyMappingFile::load("a.keys");
		counts.keyboards += keyboard.isValid() ? 1 : 0;
		keyboard.save();
		const std::string written = onlyFile;
		CHECK(written == oldKeyboardText(keyboard), json);
		for (auto& player : keyboard.players)
			for (auto& mapping : player.mappings)
				CHECK(mapping.toTargetString() == OldKeys::toTargetString(mapping), json);
		onlyFile = json;
		countStops(counts, [&]
		    { CHECK(written == oldKeyboardText(loadOldKeyboard("a.keys")), json + written); });
	}
	std::string randomP2k()
	{
		std::string text;
		for (size_t count = generator() % 10; count > 0; --count)
			text += pick({ "0:", "0:", "1:", " 1:", "3:", "4:", "", ";" }) + pick({ "a", " Start ", "j1up", "L1", "joystick1up", "", "wrong", "hotkey" }) + pick({ "=", " = ", "==", " ", "=a=" }) + pick({ "enter", " ESC ", "s06", ":", "~", "left", "KEY_A", "", "f12", "\"" }) + pick({ "", "", ";comment", ";; Description ", ";;", " ; ; no", ";;;a" }) + pick({ "\n", "\n", "\r\n", "\n\n" });
		return text;
	}

	// A line without a button was for the first one of the list
	void testNoButton()
	{
		onlyFile = "0: = esc\n0:a=b";
		const KeyMappingFile keyboard = KeyMappingFile::fromP2k("a.p2k");
		CHECK(keyboard.players.size() == 1 && keyboard.players[0].mappings.size() == 1, onlyFile);
		CHECK(OldKeys::fromP2k("a.p2k").players[0].mappings.size() == 2, onlyFile);
	}

	size_t compareP2k()
	{
		onlyFile = randomP2k();
		if (onlyFile.find(": =") != std::string::npos)
			return 0;   // see testNoButton
		const std::string file = onlyFile;
		KeyMappingFile keyboard = KeyMappingFile::fromP2k("a.p2k");
		const KeyMappingFile old = OldKeys::fromP2k("a.p2k");
		CHECK(keyboard.players.size() == old.players.size() && oldKeyboardText(keyboard) == oldKeyboardText(old), file);
		return keyboard.players.size();
	}
}   // namespace

int main()
{
	testNoButton();
	Counts counts;
	for (int i = 0; i < 10000; ++i)
	{
		hasErrors = oneIn(2);
		compareCatalog(counts);
		compareRelease(counts);
		compareVersion();
		compareNewest(counts);
		compareKeyboard(counts);
		counts.players += compareP2k();
	}
	CHECK(counts.catalogs > 1500 && counts.releases > 2000 && counts.lists > 1000 && counts.keyboards > 2000 && counts.players > 2000, "too few right files");
	std::printf("%zu catalogs, %zu releases, %zu lists of releases, %zu keyboard files, %zu files that could stop the program\n", counts.catalogs, counts.releases, counts.lists, counts.keyboards, counts.stopped);
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
