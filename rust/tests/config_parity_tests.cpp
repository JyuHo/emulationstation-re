// Compares the configuration of the system read and written in Rust with the C++ code of SystemConf it replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_settings.h"
#include "reference/SystemConf.h"
#include "utils/RustText.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <random>
#include <set>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace
{
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	typedef std::map<std::string, std::string> Values;

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string randomKey()
	{
		return pick({ "a", "ab", "audio.device", "audio.volume", "global.retroachievements", "global.retroachievements.password", "wifi.enabled", "kodi.enabled", "snes[\"Game (Europe).sfc\"].core" });
	}

	std::string randomValue()
	{
		return pick({ "", "0", "1", "auto", "a b", "x=y", "#x", "\xC3\xA9", "\xFF", "a=1", " auto", "1\r" });
	}

	std::string readFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	std::string randomText()
	{
		std::string text;
		for (size_t count = generator() % 14; count > 0; --count)
		{
			text += pick({ "", "", "", "#", ";", "# ", " ", "##", "x" });
			switch (generator() % 6)
			{
			case 0:
				text += pick({ "", "=", "comment", "a", "a=", "=1", "$", "ab" });
				break;
			default:
				text += randomKey() + pick({ "=", "=", "=", " = ", "" }) + randomValue();
				break;
			}
			text += count == 1 && generator() % 3 == 0 ? "" : "\n";
		}
		return text;
	}

	// The values that a key had without a line in the file
	const Values FIRST = {
		{ "kodi.enabled", "1" },
		{ "kodi.atstartup", "0" },
		{ "audio.bgmusic", "1" },
		{ "wifi.enabled", "0" },
		{ "system.hostname", "emulationstation" },
		{ "global.retroachievements", "0" },
		{ "global.retroachievements.hardcore", "0" },
		{ "global.retroachievements.leaderboards", "0" },
		{ "global.retroachievements.verbose", "0" },
		{ "global.retroachievements.screenshot", "0" },
		{ "global.retroachievements.username", "" },
		{ "global.retroachievements.password", "" },
		{ "global.netplay_public_announce", "1" },
		{ "global.ai_service_enabled", "0" },
	};

	std::string get(const EsConfig* config, const std::string& key)
	{
		std::string value;
		es_config_get(config, view(key), &value, Utils::RustText::append);
		return value;
	}

	void compare(const EsConfig* config, const Values& values, const std::string& text)
	{
		for (const std::string start : { "", "a", "audio", "global.retro", "wifi", "none" })
		{
			std::vector<std::string> keys;
			es_config_keys(config, view(start), &keys, Utils::RustText::addItem);
			std::vector<std::string> oldKeys;
			for (auto it = values.lower_bound(start); it != values.cend() && it->first.compare(0, start.size(), start) == 0; ++it)
				oldKeys.push_back(it->first);
			CHECK(keys == oldKeys, start + " of " + text);
		}
		for (const auto& [key, value] : values)
			CHECK(get(config, key) == value, key + " of " + text);
		for (const auto& [key, value] : FIRST)
			if (values.count(key) == 0)
				CHECK(get(config, key) == value, key + " of " + text);
	}

	void testFiles(const std::string& folder)
	{
		const std::string path = folder + "/new.conf";
		const std::string oldPath = folder + "/old.conf";
		for (int i = 0; i < 10000; ++i)
		{
			const std::string text = randomText();
			std::ofstream(path, std::ios::binary) << text;
			std::ofstream(oldPath, std::ios::binary) << text;

			bool isRead = false;
			EsConfig* config = es_config_open(view(path), &isRead);
			Values values;
			CHECK(isRead && Reference::loadSystemConf(oldPath, values), text);
			compare(config, values, text);

			std::set<std::string> changed;
			for (size_t count = generator() % 5; count > 0; --count)
			{
				const std::string key = randomKey();
				const std::string value = randomValue();
				const bool isChanged = values.count(key) == 0 || values[key] != value;
				CHECK(es_config_set(config, view(key), view(value)) == isChanged, text);
				if (!isChanged)
					continue;
				values[key] = value;
				changed.insert(key);
			}
			compare(config, values, text);

			CHECK(es_config_save(config) == (changed.empty() ? ES_SETTINGS_UNCHANGED : ES_SETTINGS_SAVED), text);
			if (!changed.empty())
				CHECK(Reference::saveSystemConf(oldPath, values, changed), text);
			CHECK(readFile(path) == readFile(oldPath), text);
			CHECK(es_config_save(config) == ES_SETTINGS_UNCHANGED, text);
			es_config_close(config);
		}

		struct stat info{};
		CHECK(stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0600, path);
		bool isRead = true;
		EsConfig* none = es_config_open(view(folder + "/none"), &isRead);
		compare(none, {}, folder);
		CHECK(!isRead && es_config_set(none, view("a"), view("b")) && es_config_save(none) == ES_SETTINGS_FAILED, folder);
		es_config_close(none);
	}
}   // namespace

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-config-parity-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testFiles(folder);
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
