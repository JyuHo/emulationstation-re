// The hash of the .7z archives, with programs made for the test in place of 7-Zip: one that works, one that stops in the
// middle, and none. Built with -DES_TESTS=ON, run with ctest.

#include "SevenZip.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

namespace
{
	int failures = 0;

	void check(int line, const std::string& result, const std::string& expected)
	{
		if (result != expected)
		{
			++failures;
			std::fprintf(stderr, "%s:%d: \"%s\" instead of \"%s\"\n", __FILE__, line, result.c_str(), expected.c_str());
		}
	}

#define CHECK(result, expected) check(__LINE__, (result), (expected))

	void write(const std::filesystem::path& program, const std::string& script)
	{
		std::ofstream(program) << "#!/bin/sh\n"
		                       << script << "\n";
		std::filesystem::permissions(program, std::filesystem::perms::owner_all);
	}
}   // namespace

int main()
{
	const auto root = std::filesystem::temp_directory_path() / ("es-7z-" + std::to_string(getpid()));
	const std::string folder = (root / "programs").string();
	std::filesystem::create_directories(folder);
	const std::string path = folder + ":/no/such/folder";
	setenv("PATH", path.c_str(), 1);
	const std::string archive = (root / "it's a game.7z").string();
	std::ofstream(archive) << "hello";

	// Without 7-Zip
	CHECK(SevenZip::command(), "7zr");
	CHECK(SevenZip::md5(archive), "");

	// The program gets "x -so <archive>"
	write(folder + "/7za", "[ \"$1 $2\" = 'x -so' ] && while IFS= read -r line || [ -n \"$line\" ]; do printf %s \"$line\"; done < \"$3\"");
	CHECK(SevenZip::command(), "7za");
	CHECK(SevenZip::md5(archive), "5d41402abc4b2a76b9719d911017c592");
	CHECK(SevenZip::md5((root / "missing.7z").string()), "");

	// A damaged archive: a part comes out, then an error
	write(folder + "/7z", "printf hel; exit 2");
	CHECK(SevenZip::command(), "7z");
	CHECK(SevenZip::md5(archive), "");

	// Nothing comes out
	write(folder + "/7zr", "exit 0");
	CHECK(SevenZip::command(), "7zr");
	CHECK(SevenZip::md5(archive), "");

	// The folder comes first, without a CRC
	write(folder + "/7zr", "[ \"$1 $2\" = 'l -slt' ] && printf 'Path = a\\nCRC = \\n\\nPath = b\\nCRC = 3610A686\\n\\nPath = c\\nCRC = 6C09FF9D\\n'");
	CHECK(SevenZip::crc32(archive), "3610A686");
	write(folder + "/7zr", "printf 'CRC = \\n'");
	CHECK(SevenZip::crc32(archive), "");
	write(folder + "/7zr", "printf 'CRC = 3610A686\\n'; exit 2");
	CHECK(SevenZip::crc32(archive), "");

	for (const char* unknown : { "", "d41d8cd98f00b204e9800998ecf8427e", "D41D8CD98F00B204E9800998ECF8427E" })
		CHECK(SevenZip::isKnownHash(unknown) ? "known" : "unknown", "unknown");
	CHECK(SevenZip::isKnownHash("5D41402ABC4B2A76B9719D911017C592") ? "known" : "unknown", "known");

	std::filesystem::remove_all(root);
	if (failures == 0)
		std::printf("The .7z archives are hashed as expected\n");
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
