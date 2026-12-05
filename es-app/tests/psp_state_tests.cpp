// Unit tests for the PPSSPP save-state layout.
// Built with -DES_TESTS=ON, run with ctest.

#include "GameIdentity.h"
#include "SaveStateConfigFile.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <cstdio>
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

	void writeFile(const std::filesystem::path& path, const std::vector<unsigned char>& data)
	{
		std::ofstream file(path, std::ios::binary);
		file.write(reinterpret_cast<const char*>(data.data()), (std::streamsize)data.size());
	}

	void putLe16(std::vector<unsigned char>& data, size_t offset, unsigned int value)
	{
		data[offset + 0] = static_cast<unsigned char>(value & 0xFFu);
		data[offset + 1] = static_cast<unsigned char>((value >> 8u) & 0xFFu);
	}

	void putLe32(std::vector<unsigned char>& data, size_t offset, unsigned int value)
	{
		data[offset + 0] = static_cast<unsigned char>(value & 0xFFu);
		data[offset + 1] = static_cast<unsigned char>((value >> 8u) & 0xFFu);
		data[offset + 2] = static_cast<unsigned char>((value >> 16u) & 0xFFu);
		data[offset + 3] = static_cast<unsigned char>((value >> 24u) & 0xFFu);
	}

	// A minimal PARAM.SFO with DISC_ID and DISC_VERSION.
	std::vector<unsigned char> paramSfo(const std::string& discId, const std::string& discVersion)
	{
		const std::pair<const char*, std::string> entries[] = {
			{ "DISC_ID", discId },
			{ "DISC_VERSION", discVersion },
		};

		const size_t headerSize = 20;
		const size_t keyTable = headerSize + 2 * 16;
		size_t keyTableSize = 0;
		for (const auto& [key, value] : entries)
			keyTableSize += std::strlen(key) + 1;

		const size_t dataTable = keyTable + keyTableSize;
		size_t dataSize = 0;
		for (const auto& [key, value] : entries)
			dataSize += value.size() + 1;

		std::vector<unsigned char> sfo(dataTable + dataSize, 0);
		std::memcpy(sfo.data(), "\0PSF", 4);
		putLe32(sfo, 4, 0x00000101);
		putLe32(sfo, 8, (unsigned int)keyTable);
		putLe32(sfo, 12, (unsigned int)dataTable);
		putLe32(sfo, 16, 2);

		size_t keyOffset = 0;
		size_t dataOffset = 0;
		for (size_t i = 0; i < 2; ++i)
		{
			const auto& [key, value] = entries[i];
			unsigned char* entry = sfo.data() + headerSize + i * 16;
			putLe16(sfo, (size_t)(entry - sfo.data()) + 0, (unsigned int)keyOffset);
			putLe16(sfo, (size_t)(entry - sfo.data()) + 2, 0x0204);
			putLe32(sfo, (size_t)(entry - sfo.data()) + 4, (unsigned int)value.size() + 1);
			putLe32(sfo, (size_t)(entry - sfo.data()) + 8, (unsigned int)value.size() + 1);
			putLe32(sfo, (size_t)(entry - sfo.data()) + 12, (unsigned int)dataOffset);

			std::memcpy(sfo.data() + keyTable + keyOffset, key, std::strlen(key) + 1);
			keyOffset += std::strlen(key) + 1;

			std::memcpy(sfo.data() + dataTable + dataOffset, value.c_str(), value.size() + 1);
			dataOffset += value.size() + 1;
		}

		return sfo;
	}

	// A small ISO with PSP_GAME/PARAM.SFO in the root directory.
	std::vector<unsigned char> pspIso(const std::vector<unsigned char>& sfo)
	{
		std::vector<unsigned char> iso(20 * 2048, 0);

		unsigned char* pvd = iso.data() + 16 * 2048;
		pvd[0] = 1;
		std::copy_n("CD001", 5, pvd + 1);
		pvd[6] = 1;

		unsigned char* root = pvd + 156;
		root[0] = 34;
		putLe32(iso, 16 * 2048 + 156 + 2, 17);
		putLe32(iso, 16 * 2048 + 156 + 10, 2048);
		root[25] = 2;
		root[32] = 1;

		unsigned char* rootRecord = iso.data() + 17 * 2048;
		rootRecord[0] = 42;
		putLe32(iso, 17 * 2048 + 2, 18);
		putLe32(iso, 17 * 2048 + 10, 2048);
		rootRecord[25] = 2;
		rootRecord[32] = 8;
		std::copy_n("PSP_GAME", 8, rootRecord + 33);

		unsigned char* gameRecord = iso.data() + 18 * 2048;
		gameRecord[0] = 46;
		putLe32(iso, 18 * 2048 + 2, 19);
		putLe32(iso, 18 * 2048 + 10, (unsigned int)sfo.size());
		gameRecord[32] = 12;
		std::copy_n("PARAM.SFO;1", 12, gameRecord + 33);

		std::copy(sfo.begin(), sfo.end(), iso.begin() + 19 * 2048);
		return iso;
	}

	class TempDir
	{
	  public:
		TempDir()
		{
			const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
			mPath = std::filesystem::temp_directory_path() / ("es-psp-state-tests-" + std::to_string(stamp));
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

	std::string sfoString(const std::vector<unsigned char>& sfo)
	{
		return std::string(sfo.begin(), sfo.end());
	}

	void testParamSfo()
	{
		CHECK(GameIdentity::parsePspParamSfo(sfoString(paramSfo("ULUS10041", "1.00"))) == "ULUS10041_1.00");
		CHECK(GameIdentity::parsePspParamSfo(sfoString(paramSfo("NPUH10001", "2.00"))) == "NPUH10001_2.00");
		CHECK(GameIdentity::parsePspParamSfo("not a SFO").empty());
	}

	void testPspIso(TempDir& temp)
	{
		writeFile(temp.path("game.iso"), pspIso(paramSfo("ULUS10041", "1.00")));
		CHECK(GameIdentity::pspStatePrefix(temp.path("game.iso").string()) == "ULUS10041_1.00");
	}

	void testPspPatterns()
	{
		auto ppsspp = SaveStateConfig::Psp();
		std::string rom;
		int slot = -1;

		CHECK(ppsspp->matchSlotFile("ULUS10041_1.00_0.ppst", rom, slot));
		CHECK(rom == "ULUS10041_1.00");
		CHECK(slot == 0);

		CHECK(ppsspp->matchSlotFile("ULUS10041_1.00_12.ppst", rom, slot));
		CHECK(slot == 12);

		CHECK(!ppsspp->matchSlotFile("ULUS10041_1.00_0.ppst.png", rom, slot));
	}
}   // namespace

int main()
{
	TempDir temp;

	testParamSfo();
	testPspIso(temp);
	testPspPatterns();

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("psp state tests passed\n");
	return failures ? 1 : 0;
}
