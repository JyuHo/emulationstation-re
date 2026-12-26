// Dates shorter than their format, and paths of a folder whose name starts like another one.
// Built with -DES_TESTS=ON, run with ctest.

#include "Paths.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

#include <cstdio>
#include <string>
#include <vector>

// What the tested code needs from the rest of ES
bool Settings::_ClockMode12 = false;

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

bool Utils::FileSystem::exists(const std::string&, bool)
{
	return false;
}

bool Utils::FileSystem::isAbsolute(const std::string& _path)
{
	return !_path.empty() && _path[0] == '/';
}

std::vector<std::string> Utils::FileSystem::getPathList(const std::string& _path)
{
	return Utils::String::split(_path, '/', true);
}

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

	std::string read(const std::string& date, const std::string& format)
	{
		return Utils::Time::timeToString(Utils::Time::stringToTime(date, format));
	}

	void testDates()
	{
		const std::string iso = "%Y-%m-%dT%H:%M:%S";
		CHECK(read("1994-11-21T18:30:05", iso), "19941121T183005");
		CHECK(read("1994-11-21", "%Y-%m-%d"), "19941121T000000");
		CHECK(read("19941121T183005", "%Y%m%dT%H%M%S"), "19941121T183005");
		CHECK(read("1994", "%Y"), "19940101T000000");

		// a field that is missing or cut keeps its first value
		CHECK(read("1994-11-21", iso), "19941121T000000");
		CHECK(read("1994-11-21T18", iso), "19941121T180000");
		CHECK(read("1994-11-2", iso), "19941101T000000");
		CHECK(read("1994-1", iso), "19940101T000000");
		CHECK(read("1994", "%Y%"), "19940101T000000");
	}

	std::string relative(const std::string& path, const std::string& folder, bool allowHome = true)
	{
		return Utils::FileSystem::createRelativePath(path, folder, allowHome);
	}

	void testPaths()
	{
		const std::string folder = "/home/me/ROMs/gb";
		CHECK(relative("/home/me/ROMs/gb/images/x.png", folder), "./images/x.png");
		CHECK(relative("/home/me/ROMs/gb/images/x.png", folder + "/"), "./images/x.png");
		CHECK(relative(folder, folder), "");

		// "gba" starts like "gb", and is another folder
		CHECK(relative("/home/me/ROMs/gba/images/x.png", folder), "~/ROMs/gba/images/x.png");
		CHECK(relative("/home/me/ROMs/gba/images/x.png", folder, false), "/home/me/ROMs/gba/images/x.png");
		CHECK(relative("/home/me/ROMs/gb.png", folder), "~/ROMs/gb.png");

		// what is written is found again
		for (const std::string path : { "/home/me/ROMs/gba/x.png", "/home/me/ROMs/gb/x.png", "/mnt/x.png" })
			CHECK(Utils::FileSystem::resolveRelativePath(relative(path, folder), folder, true), path);

		bool contains = true;
		CHECK(Utils::FileSystem::removeCommonPath("/ROMs/gba/x", "/ROMs/gb", contains), "/ROMs/gba/x");
		CHECK(contains ? "inside" : "outside", "outside");
	}

	// the conditions of a theme reach this function too: longer than any path, with more folders
	void testLongPaths()
	{
		const std::string folders = Utils::String::replace(std::string(9000, 'x'), "x", "/x");
		CHECK(Utils::FileSystem::getCanonicalPath(folders + "/./a/../b.png"), folders + "/b.png");
	}
}   // namespace

int main()
{
	testDates();
	testPaths();
	testLongPaths();

	if (failures == 0)
		std::puts("all tests passed");

	return failures == 0 ? 0 : 1;
}
