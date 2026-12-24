// Compares the identifiers of games read by Rust with the C++ code it replaced (reference/). Built with -DES_TESTS=ON,
// run with ctest.

#include "GameIdentity.h"
#include "N64Identity.h"
#include "reference/GameIdentity.h"
#include "reference/N3dsRom.h"
#include "reference/N64Identity.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <string>
#include <unistd.h>

namespace
{
	namespace fs = std::filesystem;
	namespace now = GameIdentity;
	namespace old = reference::GameIdentity;

	int failures = 0;
	std::map<std::string, int> found;
	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced

	void compare(const char* name, const std::string& result, const std::string& expected, int round)
	{
		found[name] += expected.empty() ? 0 : 1;
		if (result != expected && ++failures <= 20)
			std::fprintf(stderr, "%s, round %d: \"%s\" instead of \"%s\"\n", name, round, result.c_str(), expected.c_str());
	}

	bool oneIn(unsigned int count)
	{
		return generator() % count == 0;
	}

	template <size_t N>
	std::string pick(const char* const (&items)[N])
	{
		return items[generator() % N];
	}

	std::string number(uint64_t value, int size)
	{
		std::string bytes;
		for (int i = 0; i < size; ++i)
			bytes.push_back(static_cast<char>(value >> (8 * i)));
		return bytes;
	}

	void put(std::string& data, size_t start, const std::string& bytes)
	{
		if (data.size() < start + bytes.size())
			data.resize(start + bytes.size());
		data.replace(start, bytes.size(), bytes);
	}

	// Changes a few bytes, or cuts the end
	void damage(std::string& data)
	{
		if (oneIn(3) && !data.empty())
			for (int count = 1 + static_cast<int>(generator() % 4); count > 0; --count)
				data[generator() % data.size()] = static_cast<char>(generator());
		if (oneIn(12) && !data.empty())
			data.resize(generator() % data.size());
	}

	void write(const fs::path& path, const std::string& data)
	{
		std::ofstream(path, std::ios::binary) << data;
	}

	std::string record(const std::string& name, uint32_t sector, uint32_t size)
	{
		std::string data = std::string(2, '\0') + number(sector, 4) + std::string(4, '\0') + number(size, 4);
		data.resize(32);
		data += static_cast<char>(name.size()) + name;
		data.resize(data.size() + generator() % 3);
		data[0] = static_cast<char>(data.size());
		return data;
	}

	std::string folder(const std::string& name, uint32_t sector, uint32_t size)
	{
		std::string data = record(std::string(1, '\0'), 17, 2048);
		for (int count = static_cast<int>(generator() % 4); count > 0; --count)
			data += record(pick({ "A.BIN;1", "SYSTEM.CN", "PARAM", "psp" }), 20, 10);
		return data + record(name, sector, size);
	}

	std::string systemCnf()
	{
		std::string text;
		for (int count = static_cast<int>(generator() % 4); count > 0; --count)
			text += pick({ "BOOT", "BOOT2", "boot2", "BOOT", "VER", "XBOOT", "BOOT BOOT" }) + pick({ "=", " = ", " =\t", "\v=\n", "==", "" }) +
			    pick({ "cdrom0:", "cdrom:", "CDROM0:", "cdrom00:", "cdrom", "cdrom1:" }) + pick({ "\\", "/", "", "\\\\" }) +
			    pick({ "SLUS_214.23", "sles_500.78", "SC ES_1\v2", "", "\xC3\xA9_1", "a\\b.c" }) + pick({ ";1", "", ";" }) + pick({ "\r\n", "\n", "", " " });
		return text;
	}

	std::string sfo()
	{
		const std::string keys = pick({ "DISC_ID", "TITLE" }) + '\0' + "DISC_VERSION" + '\0' + pick({ "DISC_ID", "X" }) + '\0';
		std::string entries;
		std::string values;
		size_t key = 0;
		const unsigned int count = 1 + static_cast<unsigned int>(generator() % 3);
		for (unsigned int i = 0; i < count; ++i)
		{
			std::string value = pick({ "ULUS10041", "1.00", "", "2.01", "NPUH" });
			value.resize(value.size() + generator() % 4);
			entries += number(key, 2) + number(0x0204, 2) + number(value.size(), 4) + number(16, 4) + number(values.size(), 4);
			values += value;
			key = keys.find('\0', key) + 1;
		}
		const size_t start = 20 + entries.size();
		std::string data = std::string("\0PSF\1\1\0\0", 8) + number(start, 4) + number(start + keys.size(), 4) + number(count, 4) + entries + keys + values;
		if (oneIn(3))
			damage(data);
		return data;
	}

	// A disc with one file, in the folder `game` when it has a name
	std::string disc(const std::string& game, const std::string& name, const std::string& content)
	{
		const auto size = [](uint32_t usual)
		{ return oneIn(10) ? usual - static_cast<uint32_t>(generator() % 2048) : usual; };
		std::string data(static_cast<size_t>(20) * 2048, '\0');
		put(data, 16 * 2048, std::string("\1CD001\1", 7));
		put(data, 16 * 2048 + 156, std::string("\x22\0", 2) + number(17, 4) + std::string(4, '\0') + number(size(4096), 4));
		const std::string file = folder(name, 19, static_cast<uint32_t>(content.size()));
		put(data, 17 * 2048, game.empty() ? file : folder(game, 18, size(2048)));
		if (!game.empty())
			put(data, 18 * 2048, file);
		put(data, 19 * 2048, content);
		data.resize((data.size() + 2047) / 2048 * 2048);
		return data;
	}

	// With what a raw image has around each sector
	std::string raw(const std::string& data)
	{
		std::string image;
		for (size_t start = 0; start < data.size(); start += 2048)
			image += std::string(16, '\1') + data.substr(start, 2048) + std::string(288, '\2');
		return image;
	}

	void compareDiscs(const fs::path& root, int round)
	{
		const bool isPsp = oneIn(2);
		std::string data = isPsp ? disc("PSP_GAME", pick({ "PARAM.SFO;1", "param.sfo", "PARAM.SFO" }), sfo()) : disc("", pick({ "SYSTEM.CNF;1", "system.cnf", "SYSTEM.CNFX" }), systemCnf());
		if (oneIn(3))
			damage(data);
		const std::string extension = pick({ ".iso", ".ISO", ".img", ".bin", ".bin", ".chd", "" });
		if (extension == ".bin" && oneIn(2))
			data = raw(data);
		const fs::path file = root / ("disc" + extension);
		write(file, data);
		compare("PlayStation", now::ps1Serial(file), old::ps1Serial(file), round);
		compare("PlayStation 2", now::ps2Serial(file), old::ps2Serial(file), round);
		compare("PSP", now::pspStatePrefix(file), old::pspStatePrefix(file), round);
		fs::remove(file);
	}

	void compareConsoles(const fs::path& root, int round)
	{
		std::string data(0x60, 'x');
		put(data, oneIn(2) ? 0 : 0x58, pick({ "GALE01", "RMGE01", "RM E01", "R\xC3\xA9_01" }));
		damage(data);
		const fs::path disc = root / ("game" + pick({ ".iso", ".gcm", ".RVZ", ".wia", ".gcz", "" }));
		write(disc, data);
		compare("Dolphin", now::dolphinGameId(disc), old::dolphinGameId(disc), round);
		fs::remove(disc);

		data.assign(0x1400, '\0');
		const size_t start = oneIn(2) ? 0 : 0x1000;
		if (start != 0)
		{
			put(data, 0x100, "NCSD");
			put(data, 0x120, number(8, 4));
		}
		put(data, start + 0x100, "NCCH");
		put(data, start + 0x118, number(generator(), 8));
		damage(data);
		write(root / "game.3ds", data);
		std::string expected;
		if (!reference::N3dsRom::programId(root / "game.3ds", expected))
			expected.clear();
		compare("Nintendo 3DS", now::n3dsProgramId(root / "game.3ds"), expected, round);
	}

	const char* const hashes[] = { "2B3873BAF8ACF06F44B6037A6D6A40C0", "11111111111111111111111111111111", "2222222222222222222222222222222a", "33333333333333333333333333333333", "short" };
	const char* const checksums[] = { "00000001 00000002", "00000001 00000003", "aabbccdd 11223344", "" };

	std::string library()
	{
		std::string text;
		for (int count = static_cast<int>(generator() % 7); count > 0; --count)
		{
			text += pick({ "[", " [ ", "[" }) + pick(hashes) + pick({ "]", " ]\r", "]", "" }) + "\n";
			for (int lines = static_cast<int>(generator() % 5); lines > 0; --lines)
				text += pick({ "GoodName=Game A (U)", "GoodName = A long name of more than thirty-two bytes", "goodname=", "; x", "#", "", "nothing", "\vPlayers=4\v" }) + "\n";
			if (!oneIn(3))
				text += pick({ "CRC=", "crc = " }) + pick(checksums) + "\n";
			if (oneIn(2))
				text += pick({ "RefMD5=", "refmd5 =" }) + pick(hashes) + "\r\n";
		}
		return text;
	}

	void compareNintendo64(const fs::path& root, int round)
	{
		// a new folder each time: the library is only read again when its date changes
		const fs::path bios = root / ("bios" + std::to_string(round));
		const fs::path list = bios / pick({ "Mupen64plus", "mupen64plus", "" }) / "mupen64plus.ini";
		fs::create_directories(list.parent_path());
		if (!oneIn(10))
			write(list, library());
		N64Identity::setDatabaseDirectory(bios);
		reference::N64Identity::setDatabaseDirectory(bios);

		std::string data(oneIn(4) ? 70001 : 0x40 + generator() % 9, '\0');
		put(data, 0, std::string("\x80\x37\x12\x40", 4));
		put(data, 0x10, std::string("\0\0\0\1\0\0\0", 7) + static_cast<char>(2 + generator() % 4));
		put(data, 0x20, pick({ "TEST GAME           ", "\xC3\xA9\0\0", "   ", "A NAME OF 20 LETTERS", "" }));
		const size_t step = size_t(1) << (generator() % 3);
		for (size_t i = 0; i + step <= data.size(); i += step)
			std::reverse(data.begin() + static_cast<ptrdiff_t>(i), data.begin() + static_cast<ptrdiff_t>(i + step));
		if (oneIn(4))
			damage(data);
		const std::string rom = bios / "game.z64";
		write(rom, data);
		for (int again = 0; again < 2; ++again)   // the second time, the names are known
		{
			compare("Mupen64Plus, state", N64Identity::statePrefix(rom), reference::N64Identity::statePrefix(rom), round);
			compare("Mupen64Plus, header", N64Identity::stateName(rom), reference::N64Identity::stateName(rom), round);
			compare("Mupen64Plus, name", N64Identity::goodName(rom), reference::N64Identity::goodName(rom), round);
		}
		fs::remove_all(bios);
	}

	// Where Rust must do better than the old code
	void testLargeFolders(const fs::path& root)
	{
		std::string data = disc("", "SYSTEM.CNF;1", "BOOT = cdrom:\\SLUS_005.94;1\r\n");
		std::string first = data.substr(static_cast<size_t>(17) * 2048, 2048);
		put(data, 18 * 2048, first);
		put(data, 17 * 2048, record("A.BIN;1", 20, 10) + std::string(300, '\0'));
		put(data, 16 * 2048 + 156 + 10, number(4096, 4));
		write(root / "large.iso", data);
		compare("second sector", now::ps1Serial(root / "large.iso"), "SLUS-00594", 0);

		data = disc("", "PSP_GAME", "");
		put(data, 17 * 2048, record("PSP_GAME", 18, 0xFFFFFFFF));
		write(root / "damaged.iso", data);
		compare("4 GB", now::pspStatePrefix(root / "damaged.iso"), "", 0);
	}
}   // namespace

int main()
{
	const fs::path root = fs::temp_directory_path() / ("es-game-id-parity-" + std::to_string(getpid()));
	fs::create_directories(root);
	for (int round = 0; round < 4000; ++round)
	{
		compareDiscs(root, round);
		compareConsoles(root, round);
		compareNintendo64(root, round);
	}
	testLargeFolders(root);
	compare("missing", now::ps2Serial(root / "missing.iso"), "", 0);
	compare("folder", now::ps2Serial(root), "", 0);
	fs::remove_all(root);

	for (const auto& [name, count] : found)
		std::printf("%s: %d found\n", name.c_str(), count);
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
