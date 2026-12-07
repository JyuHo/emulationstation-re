// Regression tests for the Mupen64Plus goodname/MD5 lookup.
#include "MupenDatabase.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "mupen_database_tests.cpp:%d: CHECK(%s) failed\n", line, expression);
			++failures;
		}
	}

	void writeFile(const std::filesystem::path& path, const std::string& contents)
	{
		std::ofstream output(path);
		output << contents;
	}
}   // namespace

#define CHECK(x) check((x), #x, __LINE__)

int main()
{
	const std::filesystem::path root = std::filesystem::temp_directory_path() / "es-re-mupen-db-tests";
	std::filesystem::remove_all(root);
	std::filesystem::create_directories(root / "Mupen64plus");

	const std::string md5 = "2B3873BAF8ACF06F44B6037A6D6A40C0";
	const std::string refMd5 = "11111111111111111111111111111111";
	writeFile(root / "Mupen64plus" / "mupen64plus.ini",
	    "[" + md5 + "]\n"
	                "GoodName=Test Game (U) [!]\n"
	                "CRC=AABBCCDD 11223344\n"
	                "\n"
	                "[" +
	        refMd5 + "]\n"
	                 "CRC=01020304 05060708\n"
	                 "RefMD5=" +
	        md5 + "\n"
	              "\n"
	              "[99999999999999999999999999999999]\n"
	              "GoodName=Duplicate CRC\n"
	              "CRC=AABBCCDD 11223344\n");

	MupenDatabase& database = MupenDatabase::instance();
	database.setDirectory(root.string());

	auto byMd5 = database.findByMd5(md5);
	CHECK(byMd5.has_value());
	CHECK(byMd5->goodName == "Test Game (U) [!]");

	auto lower = database.findByMd5("2b3873baf8acf06f44b6037a6d6a40c0");
	CHECK(lower.has_value());
	CHECK(lower->md5 == md5);

	CHECK(!database.findByMd5("FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF").has_value());

	auto byCrc = database.findByCrc(0xAABBCCDDu, 0x11223344u);
	CHECK(!byCrc.has_value());   // duplicate CRC entries are ambiguous

	auto refByMd5 = database.findByMd5(refMd5);
	CHECK(refByMd5.has_value());
	CHECK(refByMd5->goodName == "Test Game (U) [!]");

	auto refByCrc = database.findByCrc(0x01020304u, 0x05060708u);
	CHECK(refByCrc.has_value());
	CHECK(refByCrc->goodName == "Test Game (U) [!]");

	database.setDirectory("");
	std::filesystem::remove_all(root);
	return failures == 0 ? 0 : 1;
}
