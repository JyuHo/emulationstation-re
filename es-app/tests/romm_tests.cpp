// Unit tests of the RomM platform mapping and BIOS report matching.
// Built with -DES_TESTS=ON, run with ctest.

#include "romm/RommBiosData.h"
#include "romm/RommUrl.h"
#include "romm/RommPlatforms.h"

#include <cstdio>
#include <map>
#include <set>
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

	Romm::FirmwareRecord firmware(int id, const std::string& system, const std::string& file, const std::string& md5)
	{
		Romm::FirmwareRecord f;
		f.id = id;
		f.system = system;
		f.fileName = file;
		f.md5 = md5;
		return f;
	}

	void urlTests()
	{
		CHECK(Romm::normalizeUrl("") == "");
		CHECK(Romm::normalizeUrl("romm.local") == "https://romm.local");
		CHECK(Romm::normalizeUrl("romm.local/") == "https://romm.local");
		CHECK(Romm::normalizeUrl("http://romm.local/") == "http://romm.local");
		CHECK(Romm::normalizeUrl("https://romm.local///") == "https://romm.local");
		CHECK(Romm::normalizeUrl("  https://romm.local/  ") == "https://romm.local");
	}

	void platformTests()
	{
		CHECK(Romm::mapPlatformToSystem("nes", "nes", {}, { "nes" }) == "nes");
		CHECK(Romm::mapPlatformToSystem("genesis", "genesis", {}, { "megadrive" }) == "megadrive");
		CHECK(Romm::mapPlatformToSystem("unknown", "weird", { { "weird", "genesis" } }, { "megadrive" }) == "megadrive");
		CHECK(Romm::mapPlatformToSystem("unknown", "unknown", {}, { "nes" }).empty());
		CHECK(Romm::mapPlatformToSystem("famicom", "famicom", {}, { "nes" }) == "nes");
	}

	void biosReportTests()
	{
		std::vector<std::string> lines = {
			"Some message before any system",
			"> snes",
			"MISSING 0123456789abcdef0123456789abcdef bios/with space.bin",
			"INVALID 0123456789abcdef0123456789abcdef bios/broken.bin",
			"TESTED 0123456789abcdef0123456789abcdef bios/good.bin",
			"> nes",
			"MISSING aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa or bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb bios/nes.zip",
			"MISSING - bios/any-name.bin"
		};

		auto missing = Romm::parseBiosReport(lines);
		CHECK(missing.size() == 3);
		if (missing.size() == 3)
		{
			CHECK(missing[0].system == "snes");
			CHECK(missing[0].path == "bios/with space.bin");
			CHECK(missing[0].md5s.size() == 1 && missing[0].md5s[0] == "0123456789abcdef0123456789abcdef");
			CHECK(missing[1].system == "nes");
			CHECK(missing[1].path == "bios/nes.zip");
			CHECK(missing[1].md5s.size() == 2);
			CHECK(missing[2].path == "bios/any-name.bin");
			CHECK(missing[2].md5s.empty());
		}
	}

	void firmwareMatchTests()
	{
		std::vector<Romm::FirmwareRecord> records = {
			firmware(1, "snes", "first.bin", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"),
			firmware(2, "nes", "nes.zip", "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"),
			firmware(3, "nes", "other.zip", "cccccccccccccccccccccccccccccccc")
		};

		Romm::MissingBios byChecksum;
		byChecksum.system = "snes";
		byChecksum.path = "bios/nes.zip";
		byChecksum.md5s = { "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb" };
		const Romm::FirmwareRecord* match = Romm::matchFirmware(byChecksum, records);
		CHECK(match != nullptr && match->id == 2);   // same name wins over the earlier checksum match

		Romm::MissingBios byName;
		byName.system = "nes";
		byName.path = "bios/other.zip";
		match = Romm::matchFirmware(byName, records);
		CHECK(match != nullptr && match->id == 3);

		Romm::MissingBios unknown;
		unknown.system = "nes";
		unknown.path = "bios/unknown.zip";
		CHECK(Romm::matchFirmware(unknown, records) == nullptr);

		Romm::MissingBios checksumAnywhere;
		checksumAnywhere.system = "snes";
		checksumAnywhere.path = "bios/unknown.zip";
		checksumAnywhere.md5s = { "cccccccccccccccccccccccccccccccc" };
		match = Romm::matchFirmware(checksumAnywhere, records);
		CHECK(match != nullptr && match->id == 3);
	}
}   // namespace

int main()
{
	urlTests();
	platformTests();
	biosReportTests();
	firmwareMatchTests();

	if (failures != 0)
	{
		std::fprintf(stderr, "%d RomM test(s) failed\n", failures);
		return 1;
	}

	std::printf("RomM tests passed\n");
	return 0;
}
