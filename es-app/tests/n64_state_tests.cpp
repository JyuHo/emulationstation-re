// Unit tests for the Nintendo 64 identity and Mupen64Plus state names.
// Built with -DES_TESTS=ON, run with ctest.

#include "N64Identity.h"
#include "N64Rom.h"
#include "SaveStateConfigFile.h"

#include <algorithm>
#include <chrono>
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

	constexpr char kMd5[] = "2B3873BAF8ACF06F44B6037A6D6A40C0";

	void putBe32(std::vector<unsigned char>& data, std::size_t offset, unsigned int value)
	{
		data[offset + 0] = static_cast<unsigned char>((value >> 24u) & 0xFFu);
		data[offset + 1] = static_cast<unsigned char>((value >> 16u) & 0xFFu);
		data[offset + 2] = static_cast<unsigned char>((value >> 8u) & 0xFFu);
		data[offset + 3] = static_cast<unsigned char>(value & 0xFFu);
	}

	std::vector<unsigned char> makeRom()
	{
		std::vector<unsigned char> rom(0x1000, 0);
		rom[0] = 0x80;
		rom[1] = 0x37;
		rom[2] = 0x12;
		rom[3] = 0x40;
		putBe32(rom, 0x10, 0xAABBCCDD);
		putBe32(rom, 0x14, 0x11223344);

		const std::string name = "TEST GAME";
		for (std::size_t i = 0; i < 20; ++i)
			rom[0x20 + i] = i < name.size() ? name[i] : ' ';
		return rom;
	}

	std::vector<unsigned char> makeLittleRom(const std::vector<unsigned char>& canonical)
	{
		std::vector<unsigned char> little = canonical;
		for (std::size_t i = 0; i + 4 <= little.size(); i += 4)
			std::reverse(little.begin() + i, little.begin() + i + 4);
		return little;
	}

	class TempDir
	{
	  public:
		TempDir()
		{
			const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
			mPath = std::filesystem::temp_directory_path() / ("es-n64-tests-" + std::to_string(stamp));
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

		std::filesystem::path path() const
		{
			return mPath;
		}

	  private:
		std::filesystem::path mPath;
	};

	void writeFile(const std::filesystem::path& path, const void* data, std::size_t size)
	{
		std::filesystem::create_directories(path.parent_path());
		std::ofstream file(path, std::ios::binary);
		file.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
	}

	void writeFile(const std::filesystem::path& path, const std::string& data)
	{
		writeFile(path, data.data(), data.size());
	}

	void testRom()
	{
		TempDir temp;
		const std::vector<unsigned char> rom = makeRom();
		const std::vector<unsigned char> little = makeLittleRom(rom);
		writeFile(temp.path("game.z64"), rom.data(), rom.size());
		writeFile(temp.path("game.n64"), little.data(), little.size());

		N64Rom::Header header;
		CHECK(N64Rom::readHeader(temp.path("game.z64").string(), header));
		CHECK(header.name == "TEST GAME");
		CHECK(header.crc1 == 0xAABBCCDD);
		CHECK(header.crc2 == 0x11223344);

		std::string md5;
		CHECK(N64Rom::md5(temp.path("game.z64").string(), md5));
		CHECK(md5 == kMd5);
		CHECK(N64Rom::md5(temp.path("game.n64").string(), md5));
		CHECK(md5 == kMd5);
	}

	void writeDatabase(TempDir& temp)
	{
		writeFile(temp.path("mupen64plus.ini"),
		    std::string("[") + kMd5 + "]\n"
		                              "GoodName=Test Game (U) [!]\n"
		                              "CRC=AABBCCDD 11223344\n"
		                              "\n"
		                              "[00000000000000000000000000000000]\n"
		                              "GoodName=Other Game\n"
		                              "CRC=AABBCCDD 11223344\n");
	}

	void testIdentity(TempDir& temp)
	{
		writeDatabase(temp);
		N64Identity::setDatabaseDirectory(temp.path().string());

		const std::vector<unsigned char> rom = makeRom();
		writeFile(temp.path("game.z64"), rom.data(), rom.size());
		CHECK(N64Identity::stateName(temp.path("game.z64").string()) == "TEST GAME");
		CHECK(N64Identity::statePrefix(temp.path("game.z64").string()) == "Test Game (U) [!]-2B3873BA");
	}

	void testUnknownRom(TempDir& temp)
	{
		writeDatabase(temp);
		N64Identity::setDatabaseDirectory(temp.path().string());

		std::vector<unsigned char> rom = makeRom();
		rom[0x10] = 0x55;
		writeFile(temp.path("unknown.z64"), rom.data(), rom.size());

		CHECK(N64Identity::statePrefix(temp.path("unknown.z64").string()).starts_with("TEST GAME (unknown rom)-"));
	}

	void testPatterns()
	{
		auto md5 = SaveStateConfig::N64();
		std::string rom;
		int slot = -1;

		CHECK(md5->matchSlotFile("Test Game (U) [!]-2B3873BA.st1", rom, slot));
		CHECK(rom == "Test Game (U) [!]-2B3873BA");
		CHECK(slot == 1);

		auto name = SaveStateConfig::N64Name();
		CHECK(name->matchSlotFile("TEST GAME.st0", rom, slot));
		CHECK(rom == "TEST GAME");
		CHECK(slot == 0);
	}
}   // namespace

int main()
{
	TempDir temp;

	testRom();
	testIdentity(temp);
	testUnknownRom(temp);
	testPatterns();

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("n64 state tests passed\n");
	return failures ? 1 : 0;
}
