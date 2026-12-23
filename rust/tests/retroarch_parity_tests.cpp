// Compares the RetroArch files of es-launcher in Rust with the C++ code it replaced (reference/). Built with
// -DES_TESTS=ON, run with ctest.

#include "reference/ConfigFile.h"
#include "reference/RetroArchBezelCutout.h"
#include "retroarch/ConfigFile.h"
#include "retroarch/RetroArchBezelCutout.h"

#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <random>
#include <string>
#include <unistd.h>

namespace
{
	namespace fs = std::filesystem;
	namespace now = es::launcher::retroarch;
	namespace old = es::launcher::reference::retroarch;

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

	std::string randomKey()
	{
		return pick({ "video_driver", "input_a", "input_b", "Input_a", "#x", "", "a b", "\xC3\xA9" });
	}

	std::string randomValue()
	{
		return pick({ "", "1", "true", "a = b", "\"q\"", "\"", "\"\"", " x ", "# c", "\xFF" });
	}

	std::string randomConfig()
	{
		std::string text;
		for (size_t count = generator() % 10; count > 0; --count)
		{
			const std::string blank = pick({ "", "", " ", "\t" });
			const std::string line = generator() % 6 == 0 ? pick({ "", "# c = 1", "text", "=", "= 1", "\r" }) : randomKey() + blank + "=" + blank + randomValue();
			text += blank + line + pick({ "", " ", "\r" }) + (count == 1 ? pick({ "", "\n" }) : "\n");
		}
		return text;
	}

	void compareConfigs(const fs::path& file)
	{
		const std::string text = randomConfig();
		std::ofstream(file, std::ios::binary) << text;
		now::ConfigFile config = now::ConfigFile::load(file);
		old::ConfigFile reference = old::ConfigFile::load(file);
		for (size_t count = generator() % 6;; --count)
		{
			const std::string key = randomKey();
			const std::string value = randomValue();
			CHECK(config.toString() == reference.toString(), text);
			CHECK(config.get(key) == reference.get(key) && config.size() == reference.size(), text);
			if (count == 0)
				return;

			switch (generator() % 4)
			{
			case 0:
				config.remove(key);
				reference.remove(key);
				break;
			case 1:
				config.removeStartingWith(key + "i");
				reference.removeStartingWith(key + "i");
				break;
			default:
				config.set(key, value);
				reference.set(key, value);
			}
		}
	}

	std::string randomInfo()
	{
		std::string text = "{ ";
		for (const char* key : { "width", "height", "left", "top", "right", "bottom" })
		{
			const bool isSize = key[0] == 'w' || key[0] == 'h';
			const int number = static_cast<int>(generator() % (isSize ? 4000 : 900));
			if (generator() % 40 != 0)
				text += "\"" + std::string(key) + "\"" + pick({ ":", ": ", " :\n\t" }) + pick({ "", "", "", "", "+", "", "", "", "", "-" }) + std::to_string(number) + pick({ ", ", ",\n", ".5, " });
		}
		return text + pick({ "}", "", "\"opacity\": 1}" });
	}

	void compareCutouts(const fs::path& picture, const fs::path& info)
	{
		const std::string text = randomInfo();
		std::ofstream(info, std::ios::binary) << text;
		const auto cutout = now::bezel::readCutout(picture);
		const auto reference = old::bezel::readCutout(picture);
		CHECK(cutout.has_value() == reference.has_value(), text);
		if (!cutout || !reference)
			return;

		const int width = static_cast<int>(generator() % 4000) - 20;
		const int height = static_cast<int>(generator() % 2200) - 20;
		now::ConfigFile config;
		old::ConfigFile other;
		CHECK(now::bezel::setViewport(config, *cutout, width, height) == old::bezel::setViewport(other, *reference, width, height), text);
		CHECK(config.toString() == other.toString(), text);
	}
}   // namespace

int main()
{
	const fs::path folder = fs::temp_directory_path() / ("es-retroarch-parity-" + std::to_string(getpid()));
	fs::create_directories(folder);
	for (int i = 0; i < 20000; ++i)
	{
		compareConfigs(folder / "retroarch.cfg");
		compareCutouts(folder / "a.png", folder / "a.info");
	}
	fs::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
