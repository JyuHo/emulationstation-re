// Compares the settings, shell line and bezel overlay rules ported to Rust with the C++ code they replaced
// (reference/OldLauncherSettings.h, OldLauncherCommand.h, OldBezelOverlay.h). Built with -DES_TESTS=ON, run with ctest.

#include "es-launcher/Command.h"
#include "es-launcher/Settings.h"
#include "es_rust_launcher_command.h"
#include "es_rust_launcher_settings.h"
#include "es_rust_overlay.h"
#include "reference/OldBezelOverlay.h"
#include "reference/OldLauncherCommand.h"
#include "reference/OldLauncherSettings.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <random>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>
#include <vector>

namespace
{
	namespace fs = std::filesystem;
	namespace old_settings = es::launcher::reference::launcher_settings;
	namespace old_command = es::launcher::reference::launcher_command;
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& what)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for %s\n", __FILE__, line, expression, what.c_str());
	}

#define CHECK(x, what) check((x), #x, __LINE__, (what))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	bool oneIn(int count)
	{
		return generator() % static_cast<unsigned>(count) == 0;
	}

	std::string pick(std::initializer_list<const char*> texts)
	{
		return texts.begin()[generator() % texts.size()];
	}

	std::string pickFrom(const std::vector<std::string>& texts)
	{
		return texts[generator() % texts.size()];
	}

	std::string describe(const std::string& value)
	{
		std::string shown = "\"";
		for (unsigned char byte : value)
		{
			if (byte >= 32 && byte < 127 && byte != '\\')
				shown += static_cast<char>(byte);
			else
			{
				char hex[5];
				std::snprintf(hex, sizeof(hex), "\\x%02X", byte);
				shown += hex;
			}
		}
		return shown + "\"";
	}

	std::string randomFreeText(size_t maxParts = 6)
	{
		static const std::vector<std::string> parts = { "", "a", " ", "'", "\"", "\\", ";", "$(x)", "`y`", "\n", "\r", "\t", "é", "\xC3\xA9", "\xFF",
			"&&", "|", "{", "}", " ; ", "%ROM%", "a b c" };
		std::string result;
		for (size_t count = generator() % (maxParts + 1); count > 0; --count)
			result += pickFrom(parts);
		return result;
	}

	// ---- Settings ----

	std::vector<std::string> settingsKeys()
	{
		return { "a", "b", "p.x", "p.y", "p.", "p", "p.x.y", "", "k", "auto", "AUTO", std::string("x\0y", 3), std::string("\xFF", 1),
			std::string("p.\xFF", 3), "a.b", "P.x", "long.key.name" };
	}

	std::vector<std::string> settingsValues()
	{
		return { "", "auto", "AUTO", "Auto", "true", "false", "on", "off", "yes", "no", "1", "0", "2", "-1", "+5", "+0", "-0", "07", "-07",
			" 5", "5 ", "\t5", "5\t", "2147483647", "-2147483648", "2147483648", "-2147483649", "4294967296", "99999999999",
			std::string("1\0tail", 6), std::string("\xFF", 1), "none", "4/3", "a b", "x" };
	}

	es::launcher::Settings::Layer randomLayer(const std::vector<std::string>& keys, const std::vector<std::string>& values)
	{
		es::launcher::Settings::Layer layer;
		for (const std::string& key : keys)
			if (oneIn(3))
				layer[key] = pickFrom(values);
		return layer;
	}

	void compareSettings(const es::launcher::Settings::Layer& global, const es::launcher::Settings::Layer& system,
	    const es::launcher::Settings::Layer& game)
	{
		const old_settings::Settings old(global, system, game);
		const es::launcher::Settings now(global, system, game);
		const std::vector<std::string> keys = { "a", "b", "p.x", "p.y", "p.", "p", "k", "", "auto", "missing", std::string("x\0y", 3),
			std::string("\xFF", 1), std::string("p.\xFF", 3), "a.b", "P.x" };
		const std::vector<std::string> prefixes = { "", "p.", "p", "p.x", "a", "P.", std::string("\xFF", 1), std::string("p.\xFF", 3), "missing" };
		const std::vector<std::string> fallbacks = { "", "fallback", std::string("f\0x", 3), std::string("\xFE", 1) };
		std::vector<std::string> allKeys = keys;
		allKeys.push_back("long.key.name");
		allKeys.push_back("x\x00y");

		for (const std::string& key : allKeys)
		{
			const std::optional<std::string> oldValue = old.get(key);
			const std::optional<std::string> newValue = now.get(key);
			CHECK(oldValue.has_value() == newValue.has_value(), "get presence " + describe(key));
			if (oldValue)
				CHECK(*oldValue == *newValue, "get value " + describe(key));
			CHECK(old.isSet(key) == now.isSet(key), "isSet " + describe(key));
			CHECK(old.getBool(key, false) == now.getBool(key, false), "getBool false " + describe(key));
			CHECK(old.getBool(key, true) == now.getBool(key, true), "getBool true " + describe(key));
			for (const int fallback : { 0, -7, 42 })
				CHECK(old.getInt(key, fallback) == now.getInt(key, fallback), "getInt " + describe(key));
			for (const std::string& fallback : fallbacks)
				CHECK(old.getString(key, fallback) == now.getString(key, fallback), "getString " + describe(key));
			if (oldValue && oneIn(8))
				CHECK(old.getString(key) == now.getString(key), "getString default " + describe(key));
		}

		for (const std::string& prefix : prefixes)
		{
			const auto oldMap = old.withPrefix(prefix);
			const auto newMap = now.withPrefix(prefix);
			CHECK(oldMap == newMap, "withPrefix " + describe(prefix));
			CHECK(std::equal(oldMap.begin(), oldMap.end(), newMap.begin(), newMap.end()), "withPrefix order " + describe(prefix));
		}
	}

	void testSettings()
	{
		const std::vector<std::string> keys = settingsKeys();
		const std::vector<std::string> values = settingsValues();
		for (int i = 0; i < 1200; ++i)
			compareSettings(randomLayer(keys, values), randomLayer(keys, values), randomLayer(keys, values));

		// every value of the tricky list, on a single key, for all methods
		for (const std::string& value : values)
			compareSettings({ { "k", value } }, {}, {});
		const std::string nulKey("x\0y", 3);
		compareSettings({ { nulKey, "1" } }, {}, { { nulKey, "auto" } });
		compareSettings({ { "a", "1" }, { "k", "global" } }, { { "k", "system" } }, { { "k", "auto" } });
		compareSettings({ { "k", "1" } }, { { "k", "0" } }, { { "k", "" } });
		compareSettings({ { "k", "yes" } }, { { "k", "no" } }, { { "k", "auto" } });
		compareSettings({ { "p.x", "1" }, { "p.y", "auto" }, { "p.", "auto" }, { "p", "2" }, { std::string("X", 1), "3" } },
		    { { "p.x", "2" }, { "p.y", "4" } }, { { "p.x", "" }, { "p.z", "5" } });

		// The order of the keys given by the FFI callback is the one of the reference std::map
		const es::launcher::Settings::Layer global = { { "p.\x7F", "g1" }, { "p.\xFF", "g2" }, { "p.a", "g3" }, { "p", "g4" } };
		const es::launcher::Settings::Layer system = { { "p.\x80", "s1" }, { "p.b", "s2" } };
		const es::launcher::Settings::Layer game = { { "p.a", "game" }, { "p.c", "auto" } };
		const old_settings::Settings old(global, system, game);

		std::vector<EsLauncherSetting> globalItems, systemItems, gameItems;
		const auto addItems = [](std::vector<EsLauncherSetting>& items, const es::launcher::Settings::Layer& layer)
		{
			for (const auto& [key, value] : layer)
				items.push_back({ view(key), view(value) });
		};
		addItems(globalItems, global);
		addItems(systemItems, system);
		addItems(gameItems, game);
		const EsLauncherSettingsLayers layers = {
			{ globalItems.data(), globalItems.size() },
			{ systemItems.data(), systemItems.size() },
			{ gameItems.data(), gameItems.size() },
		};
		for (const std::string& prefix : { std::string("p."), std::string(""), std::string("p.\xFF") })
		{
			std::vector<std::pair<std::string, std::string>> found;
			es_launcher_settings_prefix(&layers, view(prefix), &found,
			    [](void* out, EsText key, EsText value) noexcept
			    {
				    static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(text(key), text(value));
			    });
			const auto expected = old.withPrefix(prefix);
			const std::vector<std::pair<std::string, std::string>> wanted(expected.begin(), expected.end());
			CHECK(found == wanted, "FFI prefix order " + describe(prefix));
		}
	}

	// ---- Command ----

	std::string randomEnvName()
	{
		return pick({ "A", "B", "EMPTY", "A B", "A=B", "é", "\xFF", "", "VAR_1", "it's" });
	}

	void testCommand()
	{
		std::vector<std::string> words;
		for (const char* word : { "abc", "", "it's", "a b;$(rm -rf /)", "'", "\"", "a\nb", "\xFF", "é", "x=y", ";", "&&", " ", "\\" })
			words.emplace_back(word);
		for (const std::string& word : words)
		{
			CHECK(es::launcher::shellQuote(word) == old_command::shellQuote(word), "shellQuote " + describe(word));
			std::string quoted;
			es_launcher_shell_quote(view(word), &quoted, Utils::RustText::append);
			CHECK(quoted == old_command::shellQuote(word), "FFI shellQuote " + describe(word));
		}

		for (int i = 0; i < 12000; ++i)
		{
			old_command::Command old;
			es::launcher::Command now;
			for (size_t count = generator() % 5; count > 0; --count)
			{
				const std::string name = randomEnvName();
				const std::string value = randomFreeText(4);
				old.env[name] = value;
				now.env[name] = value;
			}
			for (size_t count = generator() % 5; count > 0; --count)
			{
				const std::string argument = randomFreeText(4);
				old.argv.push_back(argument);
				now.argv.push_back(argument);
			}
			for (size_t steps = generator() % 3; steps > 0; --steps)
			{
				old.before.emplace_back();
				now.before.emplace_back();
				for (size_t count = generator() % 4; count > 0; --count)
				{
					const std::string argument = randomFreeText(4);
					old.before.back().push_back(argument);
					now.before.back().push_back(argument);
				}
			}
			const std::string folder = pick({ "", "/tmp", "/tmp/x y", "/it's/a", "/a;b/$(x)", "/é/\xFF", "C:/a b", "." });
			old.workingDirectory = folder;
			now.workingDirectory = folder;
			const std::string expected = old.toShellLine();
			const std::string actual = now.toShellLine();
			CHECK(actual == expected, "toShellLine " + describe(actual) + " != " + describe(expected));
		}
	}

	// ---- Bezel overlays ----

	std::string randomInfo()
	{
		static const std::vector<std::string> keys = { "width", "height", "left", "top", "right", "bottom", "other" };
		static const std::vector<std::string> values = { "0", "1", "-1", "+2", "  +3", "\t-4", "1920", "1080", "240", "2147483647", "-2147483648",
			"2147483648", "-2147483649", "4294967296", "99999999999", "-99999999999", "999999999999999999999999999999",
			"-999999999999999999999999999999", "12x", "-", "+", "", "ABC", "  -0", "007" };
		std::string text = pick({ "", "{", "{ ", "{ \"opacity\": 1, ", "prefix \"width\": 123 " });
		for (size_t count = generator() % 12; count > 0; --count)
		{
			const std::string key = pickFrom(keys);
			const std::string value = pickFrom(values);
			if (oneIn(7))
				text += std::string("\0", 1);
			text += pick({ "", ", ", " ", "x", "\n", " : " });
			text += "\"" + key + "\"";
			text += pick({ ":", " : ", "::", "", ": \"" });
			text += pick({ "", " ", "\t", "\"" });
			text += value;
			text += pick({ "", ",", "x", "}", " \"width\": 5" });
		}
		return text;
	}

	void compareCutoutText(const std::string& text)
	{
		const old_bezel_overlay::Cutout expected = old_bezel_overlay::readCutoutText(text);
		const EsBezelCutout actual = es_bezel_cutout(reinterpret_cast<const uint8_t*>(text.data()), text.size());
		CHECK(actual.width == expected.width && actual.height == expected.height && actual.left == expected.left && actual.top == expected.top && actual.right == expected.right && actual.bottom == expected.bottom,
		    "cutout text " + describe(text));
	}

	void testCutout()
	{
		const old_bezel_overlay::Cutout defaults;
		const EsBezelCutout empty = es_bezel_cutout(nullptr, 0);
		CHECK(empty.width == defaults.width && empty.height == defaults.height && empty.left == defaults.left && empty.top == defaults.top && empty.right == defaults.right && empty.bottom == defaults.bottom,
		    "cutout defaults");
		for (const char* text : { "", "{ \"width\": 1, \"height\": 2, \"left\": 3, \"top\": 4, \"right\": 5, \"bottom\": 6 }", "\"width\" \"height\": 7",
		         "{\"width\": 2147483648, \"width\": 3}" })
			compareCutoutText(std::string(text));
		compareCutoutText(std::string("\"left\": 12\0\"right\": 5", 21));
		for (int i = 0; i < 3000; ++i)
			compareCutoutText(randomInfo());
	}

	void compareCutoutFiles()
	{
		const fs::path root = fs::temp_directory_path() / ("es-bezel-parity-" + std::to_string(getpid()));
		fs::remove_all(root);
		fs::create_directories(root);
		for (int i = 0; i < 120; ++i)
		{
			const fs::path picture = root / pick({ "a.png", "a.PNG", "a", "a.b.c.png", "dir.with.dot/pic.png", "plain" });
			fs::create_directories(picture.parent_path());
			fs::path infoPath = picture;
			infoPath.replace_extension(".info");
			const std::string text = randomInfo();
			if (!oneIn(5))
			{
				std::ofstream(infoPath, std::ios::binary) << text;
			}
			else
			{
				std::error_code ignored;
				fs::remove(infoPath, ignored);
			}

			const old_bezel_overlay::Cutout expected = old_bezel_overlay::readCutout(picture.c_str());
			std::ifstream info(infoPath);
			std::string readText;
			if (info)
				readText.assign(std::istreambuf_iterator<char>(info), std::istreambuf_iterator<char>());
			const EsBezelCutout actual = es_bezel_cutout(reinterpret_cast<const uint8_t*>(readText.data()), readText.size());
			CHECK(actual.width == expected.width && actual.height == expected.height && actual.left == expected.left && actual.top == expected.top && actual.right == expected.right && actual.bottom == expected.bottom,
			    "cutout file " + picture.string());
		}
		fs::remove_all(root);
	}

	std::vector<uint8_t> randomPixels(size_t length)
	{
		std::vector<uint8_t> pixels(length);
		for (uint8_t& byte : pixels)
			byte = static_cast<uint8_t>(generator());
		return pixels;
	}

	void compareWayland(const old_bezel_overlay::Image& image, const old_bezel_overlay::Cutout& cutout, int width, int height)
	{
		std::vector<std::uint32_t> expected(static_cast<size_t>(width) * height);
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
				expected[static_cast<size_t>(y) * width + x] = old_bezel_overlay::pixelAt(image, cutout, x, y, width, height);

		std::vector<uint8_t> actual(static_cast<size_t>(width) * height * 4, 0xA5);
		const EsBezelCutout ffi = { cutout.width, cutout.height, cutout.left, cutout.top, cutout.right, cutout.bottom };
		es_bezel_overlay_pixels(image.pixels.data(), image.width, image.height, actual.data(), width, height, &ffi);
		CHECK(std::memcmp(actual.data(), expected.data(), expected.size() * 4) == 0,
		    "wayland pixels " + std::to_string(image.width) + "x" + std::to_string(image.height) + " -> " + std::to_string(width) + "x" + std::to_string(height));
	}

	void testWayland()
	{
		for (int i = 0; i < 400; ++i)
		{
			old_bezel_overlay::Image image;
			image.width = 1 + static_cast<int>(generator() % 13);
			image.height = 1 + static_cast<int>(generator() % 13);
			image.pixels = randomPixels(static_cast<size_t>(image.width) * image.height * 4);

			old_bezel_overlay::Cutout cutout;
			if (oneIn(4))
			{
				// keep the defaults
			}
			else
			{
				cutout.width = static_cast<int>(generator() % 40) - 10;
				cutout.height = static_cast<int>(generator() % 40) - 10;
				cutout.left = static_cast<int>(generator() % 25) - 8;
				cutout.top = static_cast<int>(generator() % 25) - 8;
				cutout.right = static_cast<int>(generator() % 25) - 8;
				cutout.bottom = static_cast<int>(generator() % 25) - 8;
			}
			if (oneIn(6))
			{
				// no room for the game
				cutout.width = cutout.left + cutout.right;
			}
			if (oneIn(25))
			{
				cutout.width = 1920;
				cutout.height = 1080;
				cutout.left = 240;
				cutout.top = 0;
				cutout.right = 240;
				cutout.bottom = 0;
			}
			const int width = 1 + static_cast<int>(generator() % 23);
			const int height = 1 + static_cast<int>(generator() % 23);
			compareWayland(image, cutout, width, height);
		}

		// premultiplication of every alpha value, with colors that round down
		old_bezel_overlay::Image image;
		image.width = 4;
		image.height = 1;
		image.pixels = { 255, 128, 1, 0, 255, 128, 1, 1, 255, 128, 1, 127, 255, 128, 1, 128, 255, 128, 1, 254, 255, 128, 1, 255,
			10, 20, 30, 63, 200, 100, 50, 200, 0, 0, 0, 255, 1, 2, 3, 64, 254, 128, 64, 192, 17, 33, 65, 129 };
		old_bezel_overlay::Cutout cutout = { 4, 1, 0, 0, 0, 0 };
		compareWayland(image, cutout, 4, 1);
		compareWayland(image, cutout, 9, 7);
	}

	void compareX11()
	{
		for (int i = 0; i < 400; ++i)
		{
			const int sourceWidth = 1 + static_cast<int>(generator() % 17);
			const int sourceHeight = 1 + static_cast<int>(generator() % 17);
			const int outputWidth = 1 + static_cast<int>(generator() % 23);
			const int outputHeight = 1 + static_cast<int>(generator() % 23);
			const std::vector<uint8_t> rgba = randomPixels(static_cast<size_t>(sourceWidth) * sourceHeight * 4);
			const int pitch = sourceWidth * 4;
			std::vector<std::uint32_t> expected(static_cast<size_t>(outputWidth) * outputHeight);
			for (int y = 0; y < outputHeight; ++y)
				for (int x = 0; x < outputWidth; ++x)
					expected[static_cast<size_t>(y) * outputWidth + x] = old_bezel_overlay::x11PixelAt(rgba.data(), x, y, outputWidth,
					    outputHeight, sourceWidth, sourceHeight, pitch);

			std::vector<uint8_t> actual(expected.size() * 4, 0xA5);
			es_overlay_pixels_native(rgba.data(), static_cast<size_t>(sourceWidth), static_cast<size_t>(sourceHeight), actual.data(),
			    static_cast<size_t>(outputWidth), static_cast<size_t>(outputHeight));
			CHECK(std::memcmp(actual.data(), expected.data(), expected.size() * 4) == 0, "x11 pixels");
		}
	}
}   // namespace

int main()
{
	testSettings();
	testCommand();
	testCutout();
	compareCutoutFiles();
	testWayland();
	compareX11();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
