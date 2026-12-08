// Unit tests for the Nintendo 3DS program ID and Azahar state names.
// Built with -DES_TESTS=ON, run with ctest.

#include "N3dsRom.h"
#include "SaveStateConfigFile.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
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

	constexpr std::uint64_t kProgramId = 0x0004000000030600;
	constexpr char kProgramIdText[] = "0004000000030600";

	void putLe64(std::vector<unsigned char>& data, std::size_t offset, std::uint64_t value)
	{
		for (int i = 0; i < 8; ++i)
			data[offset + i] = static_cast<unsigned char>((value >> (8u * i)) & 0xFFu);
	}

	void writeFile(const std::filesystem::path& path, const std::vector<unsigned char>& data)
	{
		std::filesystem::create_directories(path.parent_path());
		std::ofstream file(path, std::ios::binary);
		file.write(reinterpret_cast<const char*>(data.data()), (std::streamsize)data.size());
	}

	class TempDir
	{
	  public:
		TempDir()
		{
			const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
			mPath = std::filesystem::temp_directory_path() / ("es-n3ds-tests-" + std::to_string(stamp));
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

	void putNcch(std::vector<unsigned char>& data, std::size_t offset)
	{
		std::memcpy(data.data() + offset + 0x100, "NCCH", 4);
		putLe64(data, offset + 0x118, kProgramId);
	}

	void testCxi()
	{
		std::vector<unsigned char> cxi(0x200, 0);
		putNcch(cxi, 0);

		TempDir temp;
		writeFile(temp.path("game.cxi"), cxi);
		std::string id;
		CHECK(N3dsRom::programId(temp.path("game.cxi").string(), id));
		CHECK(id == kProgramIdText);
	}

	void testNcsd()
	{
		std::vector<unsigned char> ncsd(0x1400, 0);
		std::memcpy(ncsd.data() + 0x100, "NCSD", 4);
		// first partition: 8 * 512 = 0x1000
		ncsd[0x120] = 8;
		putNcch(ncsd, 0x1000);

		TempDir temp;
		writeFile(temp.path("game.3ds"), ncsd);
		std::string id;
		CHECK(N3dsRom::programId(temp.path("game.3ds").string(), id));
		CHECK(id == kProgramIdText);
	}

	void testPatterns()
	{
		auto azahar = SaveStateConfig::Azahar();
		std::string rom;
		int slot = -1;

		CHECK(azahar->matchSlotFile("0004000000030600.01.cst", rom, slot));
		CHECK(rom == kProgramIdText);
		CHECK(slot == 1);

		CHECK(azahar->matchSlotFile("0004000000030600.00.cst", rom, slot));
		CHECK(slot == 0);

		CHECK(!azahar->matchSlotFile("not-a-title.01.cst", rom, slot));
	}
}   // namespace

int main()
{
	testCxi();
	testNcsd();
	testPatterns();

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("n3ds state tests passed\n");
	return failures ? 1 : 0;
}
