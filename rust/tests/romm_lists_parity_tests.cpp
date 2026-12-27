// Compares the collections and the BIOS files that a RomM server lists, read in Rust, with the C++ code it replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldRommLists.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <set>

// What the tested code needs from the rest of ES
namespace Utils::FileSystem
{
	bool exists(const std::string&, bool)
	{
		return false;
	}
}   // namespace Utils::FileSystem

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			std::printf("FAILED %s\n", what.c_str());
	}

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[below(list.size())];
	}

	std::string value()
	{
		return pick({ "0", "1", "2", "7", "7", "7", "9", "-1", "-2", "7.0", "7.9", "1e30", "-0.5", "2147483647", "2147483648", "4294967303", "9223372036854775807", "9223372036854775808",
		    "true", "true", "false", "null", "\"7\"", "\"\"", "\"Mario\"", "\"a/b.BIN\"", "\"/\"", "\"c:\\\\d.bin\"", "\"AbCdEF01\"", "\"x\\u0000y\"", "\"\\u00C9t\\u00e9\"", "[]", "{}", "[7]" });
	}

	std::string games()
	{
		std::string list;
		for (size_t count = below(6); count > 0; --count)
			list += (list.empty() ? "" : ",") + (below(3) == 0 ? value() : std::to_string(below(12)));
		return "[" + list + "]";
	}

	std::string answer(std::initializer_list<const char*> names)
	{
		std::string list;
		for (size_t count = below(5); count > 0; --count)
		{
			std::string item;
			for (const char* name : names)
				if (below(5) > 0)
					item += (item.empty() ? "\"" : ",\"") + std::string(name) + "\":" + (std::string(name) == "rom_ids" && below(5) > 0 ? games() : value());
			list += (list.empty() ? "" : ",") + (below(12) == 0 ? value() : "{" + item + "}");
		}
		return below(30) == 0 ? value() : "[" + list + "]";
	}

	std::string describe(const std::vector<Romm::RommCollection>& collections)
	{
		std::string text;
		for (const auto& c : collections)
		{
			text += c.key + (c.smart ? " smart" : "") + (c.favorite ? " favorite" : "") + (c.mine ? " mine" : "") + "|" + c.owner + "|" + c.name + "|" + c.updatedAt;
			for (const auto& game : c.games)
				text += "|" + game.first + "/" + game.second;
			text += "\n";
		}
		return text;
	}

	std::string describe(const std::vector<Romm::FirmwareRecord>& files)
	{
		std::string text;
		for (const auto& f : files)
			text += std::to_string(f.id) + "|" + std::to_string(f.platformId) + "|" + f.system + "|" + f.fileName + "|" + f.md5 + "|" + std::to_string(f.size) + "\n";
		return text;
	}

	size_t compareCollections(const Romm::CollectionGames& files)
	{
		Utils::Json::Document doc;
		const std::string text = answer({ "id", "name", "updated_at", "is_favorite", "user_id", "owner_username", "rom_ids" });
		doc.parse(text);
		const bool smart = below(2) == 0;
		const long long user = below(3) == 0 ? -1 : 7;
		std::vector<Romm::RommCollection> now;
		std::vector<Romm::RommCollection> old;
		Romm::readCollections(doc.root(), smart, user, files, now);
		OldRommLists::readCollections(doc.root(), smart, user, files, old);
		check(describe(now) == describe(old), text + "\n" + describe(old) + "\n" + describe(now));
		return old.size();
	}

	size_t compareFirmware(const std::map<int, std::string>& mapping)
	{
		Utils::Json::Document doc;
		const std::string text = answer({ "id", "platform_id", "file_name", "md5_hash", "file_size_bytes", "missing_from_fs" });
		doc.parse(text);
		const std::string now = describe(Romm::readFirmware(doc.root(), mapping));
		const std::string old = describe(OldRommLists::readFirmware(doc.root(), mapping));
		check(now == old, text + "\n" + old + "\n" + now);
		return old.empty() ? 0 : 1;
	}

	std::string name()
	{
		std::string text;
		for (size_t count = below(6); count > 0; --count)
			text += pick({ "Mario", " ", ".", "/", "\\", ":", "*", "?", "\"", "<", ">", "|", ",", "\n", "\t", "\x1f", "\x7f", "-", "\xC3\xA9", "\xFF", "(RomM)" });
		return text;
	}

	size_t compareNames()
	{
		Romm::RommCollection collection;
		collection.name = name();
		collection.owner = below(3) == 0 ? "" : name();
		collection.mine = below(2) == 0;
		check(Romm::collectionDisplayName(collection) == OldRommLists::collectionDisplayName(collection), collection.name);
		check(Romm::sanitizeCollectionName(collection.name) == OldRommLists::sanitizeCollectionName(collection.name), collection.name);

		// The first names are taken
		std::set<std::string> taken;
		const auto isTaken = [&taken](const std::string& name)
		{ return taken.find(name) != taken.cend(); };
		for (size_t count = below(5); count > 0; --count)
			taken.insert(OldRommLists::freeCollectionName(collection, isTaken));
		const std::string old = OldRommLists::freeCollectionName(collection, isTaken);
		const std::string now = Romm::freeCollectionName(collection, isTaken);
		check(now == old, old + "\n" + now);
		return taken.size();
	}
}   // namespace

int main()
{
	Romm::CollectionGames files;
	for (int game = 0; game < 9; ++game)
		files[game] = { game % 2 == 0 ? "snes" : "nes", "game " + std::to_string(9 - game) };
	const std::map<int, std::string> mapping = { { 1, "snes" }, { 7, "psx" }, { 0, "nes" } };

	size_t collections = 0;
	size_t firmware = 0;
	size_t names = 0;
	for (int i = 0; i < 100000; ++i)
	{
		collections += compareCollections(files);
		firmware += compareFirmware(mapping);
		names += compareNames();
	}

	std::printf("%zu collections, %zu lists of BIOS files, %zu names taken\n", collections, firmware, names);
	if (collections < 10000 || firmware < 5000)
	{
		std::puts("too few right cases");
		return 1;
	}
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
