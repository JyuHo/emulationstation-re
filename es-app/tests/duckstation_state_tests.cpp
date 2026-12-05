// Unit tests for the DuckStation save-state layout.
// Built with -DES_TESTS=ON, run with ctest.

#include "GameIdentity.h"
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

	// A very small ISO with SYSTEM.CNF in the root directory.
	std::vector<unsigned char> systemCnfIso(const std::string& cnf)
	{
		std::vector<unsigned char> iso(19 * 2048, 0);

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

		unsigned char* directory = iso.data() + 17 * 2048;
		directory[0] = 46;
		putLe32(iso, 17 * 2048 + 2, 18);
		putLe32(iso, 17 * 2048 + 10, (unsigned int)cnf.size());
		directory[32] = 12;
		std::copy_n("SYSTEM.CNF;1", 12, directory + 33);

		std::copy(cnf.begin(), cnf.end(), iso.begin() + 18 * 2048);
		return iso;
	}

	class TempDir
	{
	  public:
		TempDir()
		{
			const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
			mPath = std::filesystem::temp_directory_path() / ("es-duckstation-tests-" + std::to_string(stamp));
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

	void testPs1SerialText()
	{
		CHECK(GameIdentity::parsePs1Serial("BOOT = cdrom:\\SLUS_005.94;1\r\n") == "SLUS-00594");
		CHECK(GameIdentity::parsePs1Serial("BOOT=cdrom0:\\SLES_012.34;1\n") == "SLES-01234");
		CHECK(GameIdentity::parsePs1Serial("BOOT2 = cdrom0:\\SLUS_214.23;1\n").empty());
	}

	void testPs1SerialIso(TempDir& temp)
	{
		writeFile(temp.path("game.iso"), systemCnfIso("BOOT = cdrom:\\SLUS_005.94;1\r\n"));
		CHECK(GameIdentity::ps1Serial(temp.path("game.iso").string()) == "SLUS-00594");
	}

	void testDuckStationPatterns()
	{
		auto duckstation = SaveStateConfig::DuckStation();
		std::string rom;
		int slot = -1;

		CHECK(duckstation->matchSlotFile("SLUS-00594_1.sav", rom, slot));
		CHECK(rom == "SLUS-00594");
		CHECK(slot == 1);

		CHECK(duckstation->matchAutoFile("SLUS-00594_resume.sav", rom));
		CHECK(rom == "SLUS-00594");

		CHECK(!duckstation->matchSlotFile("SLUS-00594_1.sav.png", rom, slot));
	}
}   // namespace

int main()
{
	TempDir temp;

	testPs1SerialText();
	testPs1SerialIso(temp);
	testDuckStationPatterns();

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("duckstation state tests passed\n");
	return failures ? 1 : 0;
}
