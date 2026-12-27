// Compares the search of the decorations in Rust with the C++ code it replaced (reference/), on made-up folders.
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/DecorationFiles.h"
#include "reference/Decorations.h"
#include "util/DecorationFiles.h"
#include "util/Decorations.h"

#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <random>
#include <string>
#include <unistd.h>

namespace
{
	namespace fs = std::filesystem;
	namespace now = es::launcher::decorations;
	namespace old = es::launcher::reference::decorations;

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

	std::string randomSet()
	{
		return pick({ "default", "Default", "default_unglazed", "default_standalone", "thebezelproject", "TheBezelProject", "mine", "Mine" });
	}

	std::string randomSystem()
	{
		return pick({ "nes", "NES", "megadrive", "genesis", "Genesis", "" });
	}

	std::string randomGame()
	{
		return pick({ "Game", "game", "Game (EU)", "G.1", "\xC3\xA9" });
	}

	std::string randomConfig()
	{
		std::string text;
		for (size_t count = generator() % 4; count > 0; --count)
			text += pick({ "overlays = 1", "overlay0_overlay = default.png", " overlay0_overlay=\"nes.png\" ", "overlay0_overlay = \"Game.png\"\r",
				        "overlay0_overlay = \"\"", "overlay0_overlay = \"", "overlay0_overlay", "\voverlay0_overlay\f=\v../default.png\f" })
			    + pick({ "\n", "\n", "" });
		return text;
	}

	void writeFile(const fs::path& path)
	{
		std::error_code error;   // a file can already have the name of a folder
		fs::create_directories(path.parent_path(), error);
		std::ofstream(path) << randomConfig();
	}

	void fill(const fs::path& root)
	{
		for (size_t count = 1 + generator() % 6; count > 0; --count)
		{
			const fs::path set = root / pick({ "a", "b" }) / randomSet();
			const std::string extension = pick({ ".png", ".cfg", ".PNG", ".Cfg" });
			switch (generator() % 5)
			{
			case 0:
				writeFile(set / ("default" + extension));
				break;
			case 1:
				writeFile(set / pick({ "", "systems", "Systems" }) / (randomSystem() + extension));
				break;
			case 2:
				writeFile(set / "games" / (randomGame() + extension));
				break;
			default:
				writeFile(set / pick({ "", "games", "GameBezels" }) / randomSystem() / (randomGame() + extension));
			}
		}
	}

	std::string text(const std::optional<fs::path>& path)
	{
		return path ? path->string() : "none";
	}

	void compare(const fs::path& root)
	{
		es::launcher::LaunchContext ctx;
		ctx.paths.decorations = { root / "a", root / "missing", root / "b" };
		ctx.game.system = randomSystem();
		ctx.game.rom = "/roms/" + randomGame() + pick({ ".zip", "" });
		const std::string choice = pick({ "", "auto", "AUTO", "none", "None", "mine", "default", "thebezelproject", "missing" });
		ctx.settings = es::launcher::Settings({ { "bezel", choice } }, {}, {});

		const std::string what = choice + ", " + ctx.game.system + ", " + ctx.game.rom.string();
		for (const bool isImage : { false, true })
		{
			const auto kind = isImage ? now::Kind::Image : now::Kind::Overlay;
			const auto oldKind = isImage ? old::Kind::Image : old::Kind::Overlay;
			CHECK(text(now::find(ctx, kind, now::Scope::RetroArch)) == text(old::find(ctx, oldKind, old::Scope::RetroArch)), what);
			CHECK(text(now::find(ctx, kind, now::Scope::Standalone)) == text(old::find(ctx, oldKind, old::Scope::Standalone)), what);

			const fs::path folder = root / "a" / randomSet();
			const std::string name = randomSystem();
			CHECK(text(now::files::overlayIn(folder, name, kind)) == text(old::files::overlayIn(folder, name, oldKind)), folder.string());
			CHECK(text(now::files::childNoCase(folder, name)) == text(old::files::childNoCase(folder, name)), folder.string());
		}
	}
}   // namespace

int main()
{
	const fs::path root = fs::temp_directory_path() / ("es-decorations-parity-" + std::to_string(getpid()));
	for (int i = 0; i < 300; ++i)
	{
		fill(root);
		for (int j = 0; j < 12; ++j)
			compare(root);
		fs::remove_all(root);
	}

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
