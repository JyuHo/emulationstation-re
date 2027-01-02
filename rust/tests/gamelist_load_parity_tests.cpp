// Reads the same lists with the Rust code and with the C++ code that it replaced (reference/OldGamelistLoad.h), then
// compares the files that they made, in which order, and the lines of the log. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_gamelist.h"
#include "reference/OldGamelistLoad.h"
#include "utils/RustText.h"
#include "utils/XmlDocument.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <unistd.h>

namespace
{
	using old_gamelist::Entry;
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::mt19937_64 generator(20261227);   // always the same data, so a failure can be reproduced

	size_t below(size_t count)
	{
		return generator() % count;
	}

	// The files of a system, and all that happened to them
	struct Files
	{
		std::string root = "/roms/nes";
		std::vector<std::pair<std::string, bool>> items;
		std::map<std::string, int> places;
		std::vector<std::string> events;

		Files()
		{
			add(0, root, root, true);
		}

		int find(const std::string& path) const
		{
			const auto it = places.find(path);
			return it == places.end() ? -1 : it->second;
		}
		bool isFolder(int item) const
		{
			return items[item].second;
		}
		const std::string& pathOf(int item) const
		{
			return items[item].first;
		}
		static bool isValidExtension(const std::string& extension)
		{
			return extension == ".zip" || extension == ".ZIP";
		}
		static bool isArcadeAsset(const std::string& path)
		{
			return path.find("bios") != std::string::npos;
		}
		static bool exists(const std::string& path)
		{
			return path.find("gone") == std::string::npos;
		}
		std::string resolve(const std::string& path) const
		{
			return path.rfind("./", 0) == 0 ? root + path.substr(1) : path;
		}
		int add(int folder, const std::string& path, const std::string& key, bool isFolder)
		{
			items.emplace_back(path, isFolder);
			places[key] = static_cast<int>(items.size()) - 1;
			events.push_back("add " + std::to_string(folder) + " " + path + " " + key + (isFolder ? "/" : ""));
			return static_cast<int>(items.size()) - 1;
		}
		void load(int item, const std::string& path, bool isFolder)
		{
			events.push_back("load " + std::to_string(item) + " " + path + (isFolder ? "/" : ""));
		}
		void log(const std::string& what)
		{
			events.push_back("log " + what);
		}
	};

	// Rust only gives back the address of a file: here, its number and one
	FileData* fileOf(int item)
	{
		return reinterpret_cast<FileData*>(static_cast<uintptr_t>(item + 1));
	}
	int itemOf(const FileData* file)
	{
		return static_cast<int>(reinterpret_cast<uintptr_t>(file)) - 1;
	}
	Files& filesOf(void* context)
	{
		return *static_cast<Files*>(context);
	}

	std::string kindOf(const std::string& line)
	{
		for (const auto& [part, kind] : std::map<std::string, std::string>{ { "is outside system path", "outside" }, { "folder doesn't already exist", "folder" }, { "extension is not known", "extension" }, { "does not exist or is arcade", "missing" }, { "Error finding/creating", "error" } })
			if (line.find(part) != std::string::npos)
				return kind;
		return line;
	}

	EsGameFiles hostOf(Files& files, EsGamelistSource source, size_t maxDepth)
	{
		return { &files, fileOf(0), view(files.root), source, maxDepth,
			[](void* context, EsText path)
			{
			    const int item = filesOf(context).find(text(path));
			    return item < 0 ? EsKnownFile{} : EsKnownFile{ fileOf(item), filesOf(context).isFolder(item) };
			},
			[](void* context, FileData* folder, EsText path, EsText key, bool isFolder) -> FileData*
			{
			    if (!isFolder && Files::isArcadeAsset(text(path)))
				    return nullptr;
			    return fileOf(filesOf(context).add(itemOf(folder), text(path), text(key), isFolder));
			},
			[](void* /*context*/, EsText extension)
			{ return text(extension) == ".zip"; },
			[](void* /*context*/, EsText path)
			{ return Files::exists(text(path)); },
			[](void* context, EsText path, void* out, EsAppend append)
			{
			    const std::string whole = filesOf(context).resolve(text(path));
			    append(out, view(whole).data, whole.size());
			},
			[](void* context, FileData* file, const EsFoundGame* found)
			{ filesOf(context).load(itemOf(file), text(found->path), found->isFolder); },
			[](void* context, bool isError, EsText line)
			{
			    const std::string kind = kindOf(text(line));
			    filesOf(context).log((kind == "error") == isError ? kind : "wrong level");
			} };
	}

	std::string anyPath(const std::string& start)
	{
		static const std::vector<std::string> folders = { "a", "b", "game.zip", "été" };
		static const std::vector<std::string> names = { "a", "b", "one.zip", "two.ZIP", "bios.zip", "gone.zip", "text.txt", "game.zip", "été.zip", "none" };
		std::string path = start;
		for (size_t depth = below(4); depth > 0; --depth)
			path += "/" + folders[below(folders.size())];
		return path + "/" + names[below(names.size())];
	}
}   // namespace

int main()
{
	const std::string disk = (std::filesystem::temp_directory_path() / ("es-gamelist-load-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(disk + "/gamelists/nes");
	const std::string file = disk + "/gamelists/nes/gamelist.xml";   // where ES looks if the folder of the games has none
	const std::string root = Files().root;
	const EsGamelistHost listHost{ {}, nullptr, [](uint8_t, EsText) {}, false };   // to read, only the log is used
	const EsGamelists lists{ view("nes"), view(root), view(root), view(disk), &listHost };
	size_t events = 0;
	int failures = 0;
	for (int round = 0; round < 20000; ++round)
	{
		Files old;
		for (size_t count = below(8); count > 0; --count)   // what the disk had
		{
			const std::string path = anyPath(old.root);
			if (old.find(path) < 0)
				old_gamelist::findOrCreateFile(old, path, old_gamelist::GAME);
		}
		Files now = old;

		std::vector<Entry> entries;
		Utils::Xml::Document document;
		Utils::Xml::Node list = document.root().appendChild("gameList");
		for (size_t count = below(12); count > 0; --count)
		{
			static const std::vector<std::string> starts = { ".", ".", ".", "/roms/nes", "/roms/nes2", "/roms" };
			const size_t tag = below(8);
			entries.push_back({ tag == 0 ? "other" : (tag < 3 ? "folder" : "game"), below(20) == 0 ? "" : anyPath(starts[below(starts.size())]) });
			list.appendChild(entries.back().tag).appendChild("path").setText(entries.back().path);
		}

		const bool trusts = below(3) == 0;
		const bool fromFile = below(2) == 0;
		const int maxDepth = static_cast<int>(below(4));
		old_gamelist::loadGamelist(old, entries, trusts, fromFile, maxDepth);

		const EsGameFiles host = hostOf(now, trusts ? ES_GAMELIST_ALONE : (fromFile ? ES_GAMELIST_DISK : ES_GAMELIST_REQUEST), static_cast<size_t>(maxDepth));
		document.save(file);
		if (fromFile)
			es_gamelists_read(&lists, &host);
		else
		{
			std::ifstream stream(file);
			const std::string received{ std::istreambuf_iterator<char>(stream), {} };
			es_gamelists_receive(&lists, view(received), &host);
		}

		const std::string path = anyPath(old.root);
		const int placed = old_gamelist::findOrCreateFile(old, path, old_gamelist::GAME);
		const int placedNow = itemOf(es_game_place(&host, view(path)));

		events += old.events.size();
		if ((old.events != now.events || std::max(placed, -1) != placedNow) && ++failures <= 5)
		{
			std::fprintf(stderr, "round %d: %zu events instead of %zu\n", round, now.events.size(), old.events.size());
			for (size_t i = 0; i < std::max(old.events.size(), now.events.size()); ++i)
				std::fprintf(stderr, "  %s | %s\n", i < old.events.size() ? old.events[i].c_str() : "", i < now.events.size() ? now.events[i].c_str() : "");
		}
	}

	std::filesystem::remove_all(disk);
	std::printf("%zu events compared\n", events);
	if (failures == 0 && events > 100000)
		std::puts("all tests passed");
	return failures == 0 && events > 100000 ? 0 : 1;
}
