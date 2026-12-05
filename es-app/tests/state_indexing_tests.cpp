// Unit tests for PCSX2/Dolphin state file patterns and game identities.
// Built with -DES_TESTS=ON, run with ctest.

#include "GameIdentity.h"
#include "SaveStateConfigFile.h"

#include <chrono>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, const char* file, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", file, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __FILE__, __LINE__)

	class TempDir
	{
	  public:
		TempDir()
		{
			const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
			mPath = std::filesystem::temp_directory_path() / ("es-state-tests-" + std::to_string(stamp));
			std::filesystem::create_directories(mPath);
		}

		~TempDir()
		{
			std::error_code error;
			std::filesystem::remove_all(mPath, error);
		}

		std::filesystem::path path(const std::string& name) const
		{
			return mPath / name;
		}

	  private:
		std::filesystem::path mPath;
	};

	void writeFile(const std::filesystem::path& path, const std::vector<unsigned char>& data)
	{
		std::ofstream file(path, std::ios::binary);
		file.write(reinterpret_cast<const char*>(data.data()), (std::streamsize)data.size());
	}

	void putLe32(std::vector<unsigned char>& data, size_t offset, unsigned int value)
	{
		data[offset + 0] = static_cast<unsigned char>(value & 0xFFu);
		data[offset + 1] = static_cast<unsigned char>((value >> 8u) & 0xFFu);
		data[offset + 2] = static_cast<unsigned char>((value >> 16u) & 0xFFu);
		data[offset + 3] = static_cast<unsigned char>((value >> 24u) & 0xFFu);
	}

	void testDolphinIds(TempDir& temp)
	{
		std::vector<unsigned char> iso(16, 0);
		std::memcpy(iso.data(), "GALE01", 6);
		writeFile(temp.path("game.iso"), iso);
		CHECK(GameIdentity::dolphinGameId(temp.path("game.iso").string()) == "GALE01");

		std::vector<unsigned char> rvz(0x60, 0);
		std::memcpy(rvz.data(), "RVZ\x01", 4);
		std::memcpy(rvz.data() + 0x58, "RMGE01", 6);
		writeFile(temp.path("game.rvz"), rvz);
		CHECK(GameIdentity::dolphinGameId(temp.path("game.rvz").string()) == "RMGE01");

		std::vector<unsigned char> wia(0x60, 0);
		std::memcpy(wia.data(), "WIA\x01", 4);
		std::memcpy(wia.data() + 0x58, "RZDE01", 6);
		writeFile(temp.path("game.wia"), wia);
		CHECK(GameIdentity::dolphinGameId(temp.path("game.wia").string()) == "RZDE01");

		std::vector<unsigned char> gcz(0x60, 0);
		writeFile(temp.path("game.gcz"), gcz);
		CHECK(GameIdentity::dolphinGameId(temp.path("game.gcz").string()).empty());
	}

	void testPs2Cnf()
	{
		CHECK(GameIdentity::parsePs2Serial("BOOT2 = cdrom0:\\SLUS_214.23;1\r\n") == "SLUS-21423");
		CHECK(GameIdentity::parsePs2Serial("BOOT2=cdrom0:\\SLES_500.78;1\n") == "SLES-50078");
		CHECK(GameIdentity::parsePs2Serial("VER=1.00\n").empty());
	}

	std::vector<unsigned char> ps2Iso(unsigned int rootSize)
	{
		const size_t sectorCount = 19;
		std::vector<unsigned char> iso(sectorCount * 2048, 0);

		unsigned char* pvd = iso.data() + 16 * 2048;
		pvd[0] = 1;
		std::copy_n("CD001", 5, pvd + 1);
		pvd[6] = 1;

		unsigned char* root = pvd + 156;
		root[0] = 34;
		putLe32(iso, 16 * 2048 + 156 + 2, 17);
		putLe32(iso, 16 * 2048 + 156 + 10, rootSize);
		root[25] = 2;
		root[32] = 1;
		root[33] = 0;

		const std::string cnf = "BOOT2 = cdrom0:\\SLUS_214.23;1\r\n";
		unsigned char* directory = iso.data() + 17 * 2048;
		const size_t recordLength = 46;
		directory[0] = (unsigned char)recordLength;
		putLe32(iso, 17 * 2048 + 2, 18);
		putLe32(iso, 17 * 2048 + 10, (unsigned int)cnf.size());
		directory[25] = 0;
		directory[32] = 12;
		std::memcpy(directory + 33, "SYSTEM.CNF;1", 12);

		std::memcpy(iso.data() + 18 * 2048, cnf.data(), cnf.size());
		return iso;
	}

	void testPs2Iso(TempDir& temp)
	{
		writeFile(temp.path("game.iso"), ps2Iso(2048));
		CHECK(GameIdentity::ps2Serial(temp.path("game.iso").string()) == "SLUS-21423");

		// A directory length that is not a multiple of the sector size used to
		// overflow the root directory buffer on the last partial sector.
		writeFile(temp.path("unaligned.iso"), ps2Iso(2049));
		CHECK(GameIdentity::ps2Serial(temp.path("unaligned.iso").string()) == "SLUS-21423");
	}

	void testStatePatterns()
	{
		auto pcsx2 = SaveStateConfig::Pcsx2();
		std::string rom;
		int slot = -1;

		CHECK(pcsx2->matchSlotFile("SLUS-21423 (7EA439F5).00.p2s", rom, slot));
		CHECK(rom == "SLUS-21423");
		CHECK(slot == 0);
		CHECK(!pcsx2->matchSlotFile("SLUS-21423 (7EA439F5).00.p2s.backup", rom, slot));

		auto dolphin = SaveStateConfig::Dolphin();
		CHECK(dolphin->matchSlotFile("GALE01.s01", rom, slot));
		CHECK(rom == "GALE01");
		CHECK(slot == 1);
		CHECK(dolphin->matchAutoFile("GALE01.sav", rom));
		CHECK(rom == "GALE01");
	}
}   // namespace

int main()
{
	TempDir temp;

	testDolphinIds(temp);
	testPs2Cnf();
	testPs2Iso(temp);
	testStatePatterns();

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("state indexing tests passed\n");
	return failures ? 1 : 0;
}
