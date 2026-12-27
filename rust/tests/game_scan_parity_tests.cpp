// Reads the same folders with the Rust code and with the C++ code that it replaced (reference/OldGameScan.h), then compares
// what they find. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_game_scan.h"
#include "reference/OldGameScan.h"
#include "utils/RustText.h"

#include <cstdio>
#include <fstream>
#include <random>
#include <unistd.h>

namespace
{
	namespace fs = std::filesystem;
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::mt19937_64 generator(20261227);   // always the same data, so a failure can be reproduced

	size_t below(size_t count)
	{
		return generator() % count;
	}

	struct Scan
	{
		const old_scan::Options& options;
		std::vector<std::string> folders;
		std::vector<std::string> lines;
	};

	bool isGame(void* context, EsText path, EsText extension) noexcept
	{
		return static_cast<Scan*>(context)->options.isGame(text(path), text(extension));
	}

	void add(void* context, EsText path, size_t parent, bool isFolder) noexcept
	{
		Scan& scan = *static_cast<Scan*>(context);
		scan.folders.push_back(text(path));
		scan.lines.push_back(scan.folders[parent] + " < " + text(path) + (isFolder ? "/" : ""));
	}

	std::vector<std::string> scanWithRust(const std::string& folder, const old_scan::Options& options)
	{
		Scan scan{ options, { folder }, {} };
		EsScanRules rules{};
		rules.system = view(options.system);
		rules.maxDepth = static_cast<size_t>(options.maxDepth);
		rules.showsHidden = options.showHidden;
		rules.readsMedias = below(2) == 0;
		rules.useCache = below(2) == 0;
		const EsScanHost host{ &scan, isGame, add };
		es_game_scan(view(folder), &rules, &host);
		return scan.lines;
	}

	std::string nameOf(bool isFolder)
	{
		static const std::vector<std::string> folders = { "One", "two", "Media", "images", "downloaded_images", "Downloaded", ".hidden", "artwork", "content", "META", "roms", "game.zip", "été", "bios.zip", "logs" };
		static const std::vector<std::string> files = { "a.zip", "B.ZIP", "c.txt", "bios.zip", ".zip", ".d.zip", "no extension", "e.f.Zip", "g.cue", "ドラゴン.zip", "h.zip.txt" };
		const auto& names = isFolder ? folders : files;
		return names[below(names.size())];
	}

	void fill(const fs::path& folder, int depth)
	{
		fs::create_directories(folder);
		for (size_t count = below(6); count > 0; --count)
		{
			const fs::path file = folder / nameOf(false);
			if (!fs::exists(file))
				std::ofstream(file).put('x');
		}
		for (size_t count = depth < 4 ? below(5) : 0; count > 0; --count)
		{
			const fs::path inside = folder / nameOf(true);
			if (!fs::exists(inside))
				fill(inside, depth + 1);
		}
		if (below(8) == 0 && !fs::exists(folder / "link"))
			fs::create_symlink(folder.parent_path() / nameOf(below(2) == 0), folder / "link");
	}
}   // namespace

int main()
{
	const fs::path root = fs::temp_directory_path() / ("es-game-scan-" + std::to_string(getpid()));
	const std::vector<std::string> systems = { "snes", "wiiu", "vpinball" };
	size_t found = 0;
	int failures = 0;
	for (int round = 0; round < 800; ++round)
	{
		const fs::path folder = root / std::to_string(round);
		fill(folder, 0);
		for (const auto& system : systems)
		{
			old_scan::Options options;
			options.system = system;
			options.showHidden = below(2) == 0;
			options.maxDepth = static_cast<int>(below(4));
			options.isGame = [](const std::string& path, const std::string& extension)
			{ return extension == ".zip" && path.find("bios") == std::string::npos; };

			const auto old = old_scan::populateFolder(folder.string(), options);
			const auto now = scanWithRust(folder.string(), options);
			found += old.size();
			if (now != old && ++failures <= 10)
				std::fprintf(stderr, "round %d, %s: %zu lines instead of %zu\n", round, system.c_str(), now.size(), old.size());
		}
	}
	const old_scan::Options none{ "snes", false, 0, [](const std::string&, const std::string&)
		{ return true; } };
	if (!scanWithRust((root / "nothing").string(), none).empty())
		++failures;
	fs::remove_all(root);

	std::printf("%zu games and folders compared\n", found);
	if (failures == 0 && found > 8000)
		std::puts("all tests passed");
	return failures == 0 && found > 8000 ? 0 : 1;
}
