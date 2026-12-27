// Compares the configuration of the system read and written in Rust with the C++ code of SystemConf it replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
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

	Values read(const std::string& path, bool& success)
	{
		Values values;
		success = es_config_read(Utils::RustText::view(path), &values, [](void* out, EsText key, EsText value)
		    { (*static_cast<Values*>(out))[Utils::RustText::text(key)] = Utils::RustText::text(value); });
		return values;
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

			bool success = false;
			Values values = read(path, success);
			Values oldValues;
			CHECK(success && Reference::loadSystemConf(oldPath, oldValues), text);
			CHECK(values == oldValues, text);

			std::set<std::string> changed;
			for (size_t count = 1 + generator() % 4; count > 0; --count)
			{
				const std::string key = randomKey();
				values[key] = randomValue();
				changed.insert(key);
			}
			std::vector<EsConfigValue> changes;
			for (const auto& key : changed)
				changes.push_back({ Utils::RustText::view(key), Utils::RustText::view(values[key]) });

			CHECK(es_config_save(Utils::RustText::view(path), changes.data(), changes.size()), text);
			CHECK(Reference::saveSystemConf(oldPath, values, changed), text);
			CHECK(readFile(path) == readFile(oldPath), text);
		}

		struct stat info{};
		CHECK(stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0600, path);
		bool success = true;
		CHECK(read(folder + "/none", success).empty() && !success, folder);
		CHECK(!es_config_save(Utils::RustText::view(folder + "/none"), nullptr, 0), folder);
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
