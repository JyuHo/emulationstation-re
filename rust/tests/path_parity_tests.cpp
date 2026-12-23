// Compares the paths computed in Rust, through Utils::FileSystem, with the C++ code they replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/FileSystemPath.h"
#include "utils/FileSystemUtil.h"
#include "Paths.h"

#include <cstdio>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

namespace
{
	std::string home = "/home/me";

	// Which files the disk has does not matter, as long as both sides see the same ones
	bool onDisk(const std::string& path)
	{
		return !path.empty() && path[0] == 'a';
	}
}

bool Utils::FileSystem::exists(const std::string& _path, bool)
{
	return onDisk(_path);
}

std::string& Paths::getHomePath()
{
	return home;
}

bool Reference::FileSystem::exists(const std::string& _path)
{
	return onDisk(_path);
}

const std::string& Reference::FileSystem::getHomePath()
{
	return home;
}

std::string Reference::FileSystem::getAbsolutePath(const std::string& _path)
{
	return getAbsolutePath(_path, Utils::FileSystem::getCWDPath());
}

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))
#define SAME(call, text) CHECK(Utils::FileSystem::call == Reference::FileSystem::call, (text))

	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	const std::vector<std::string> PIECES = {
		"/", "/", "/", "/", "/", "a", "b", "gb", "gba", "roms", ".", "..", "/../", "/./", "...", ".zip", ".png", "\\", "//", ":", "~", " ", "\xC3\xA9", "\xFF"
	};
	const std::vector<std::string> STARTS = { "", "", "/", "/home/me/", "/home/me/roms/gb", "./", "../", "~/", ":/", "/home/you/", "\\\\?\\", "./../", "/.." };

	std::string randomPath(size_t maxPieces)
	{
		std::string path = STARTS[generator() % STARTS.size()];
		for (size_t count = generator() % (maxPieces + 1); count > 0; --count)
			path += PIECES[generator() % PIECES.size()];

		return path;
	}

	// The old code was wrong for a ".." that comes back to the first folder or above it, for a folder
	// whose name is three dots or more, and after 32 folders.
	bool isMissed(const std::string& path)
	{
		int depth = -1;
		int slashes = 0;
		size_t start = 0;
		for (size_t end = path.find('/'); end != std::string::npos; end = path.find('/', start))
		{
			const std::string folder = path.substr(start, end - start);
			start = end + 1;
			if (++slashes > 32)
				return true;

			if (depth < 0 || folder.empty() || folder.find_first_not_of('.') != std::string::npos)
				++depth;
			else if (folder.size() > 2 || (folder.size() == 2 && --depth < 0))
				return true;
		}
		return false;
	}

	// What getCanonicalPath() has to clean
	std::string canonicalSource(const std::string& path)
	{
		if (Reference::FileSystem::isAbsolute(path) || !onDisk(path))
			return Reference::FileSystem::getGenericPath(path);

		return Reference::FileSystem::getGenericPath(Utils::FileSystem::getCWDPath() + "/" + path);
	}

	int compared = 0;
	int missed = 0;

	void testCanonical(const std::string& path)
	{
		const std::string source = canonicalSource(path);
		const std::string canonical = Utils::FileSystem::getCanonicalPath(path);
		const bool builtin = path.compare(0, 2, ":/") == 0;
		if (!builtin && isMissed(source))
			++missed;
		else
		{
			++compared;
			SAME(getCanonicalPath(path), path);
			CHECK(Utils::FileSystem::getAbsolutePath(path, "/base/b") == Reference::FileSystem::getAbsolutePath(path, "/base/b") || isMissed(Reference::FileSystem::getGenericPath("/base/b/" + path)), path);
		}

		// another opinion on absolute paths; it also cleans the last name, which is left alone here
		const std::string last = source.substr(source.rfind('/') + 1);
		if (!builtin && source[0] == '/' && last != "." && last != "..")
			CHECK(canonical == std::filesystem::path(source).lexically_normal().string(), path);
	}

	void testParts(const std::string& path)
	{
		SAME(getGenericPath(path), path);
		SAME(isAbsolute(path), path);
		SAME(getPathList(path), path);
		SAME(getParent(path), path);
		SAME(getFileName(path), path);
		SAME(getStem(path), path);
		if (!path.empty())   // the old getExtension() read before an empty path
		{
			SAME(getExtension(path), path);
			SAME(getExtension(path, false), path);
		}
		for (const char* extension : { "", ".", "jpg", ".jpg" })
			SAME(changeExtension(path, extension), path);
	}

	// "gba/x" was taken for a file of the folder "gb"
	bool isNeighbour(const std::string& path, const std::string& folder)
	{
		return !folder.empty() && folder.back() != '/' && path.size() > folder.size() && path.compare(0, folder.size(), folder) == 0 && path[folder.size()] != '/' && path[folder.size()] != '\\';
	}

	void testPair(const std::string& path, const std::string& folder)
	{
		const std::string both = path + "|" + folder;

		std::string expected = Reference::FileSystem::combine(folder, path);
		const std::vector<std::string> names = Reference::FileSystem::getPathList(path);
		if (path.compare(0, 3, "/..") == 0 && !names.empty() && names[0] == ".." && Reference::FileSystem::getGenericPath(folder)[0] == '/')
			expected = "/" + expected;   // the old code lost the root
		CHECK(Utils::FileSystem::combine(folder, path) == expected, both);

		bool contains = false;
		bool contained = false;
		const std::string rest = Utils::FileSystem::removeCommonPath(path, folder, contains);
		const std::string oldRest = Reference::FileSystem::removeCommonPath(path, folder, contained);
		if (isNeighbour(path, folder))
			CHECK(!contains && rest == path, both);
		else
			CHECK(contains == contained && rest == oldRest, both);

		for (const bool allowHome : { false, true })
		{
			const std::string relative = Utils::FileSystem::createRelativePath(path, folder, allowHome);
			if (!isNeighbour(path, folder))
				CHECK(relative == Reference::FileSystem::createRelativePath(path, folder, allowHome), both);
			else if (path[0] == '/')
				CHECK(relative == path || relative.compare(0, 2, "~/") == 0, both);

			std::string joined = path;
			if (path[0] == '.')
				joined = folder + path.substr(1);
			else if (path[0] == '~')
				joined = home + path.substr(1);
			if (!isMissed(canonicalSource(joined)))
				SAME(resolveRelativePath(path, folder, allowHome), both);
		}
	}

	// A path written in a gamelist must be the same one when it is read
	void testRoundTrip()
	{
		const std::vector<std::string> names = { "home", "me", "you", "roms", "gb", "gba", "a.zip", ".media", "..x", "..." };
		for (int i = 0; i < 100000; ++i)
		{
			std::string path;
			std::string folder;
			for (size_t count = 1 + generator() % 6; count > 0; --count)
				path += "/" + names[generator() % names.size()];
			for (size_t count = 1 + generator() % 4; count > 0; --count)
				folder += "/" + names[generator() % names.size()];
			if (i % 2)
				path.insert(0, folder);
			if (path == folder || home.compare(0, path.size() + 1, path + "/") == 0)
				continue;   // a folder above the home folder ends with "..", which is left alone

			for (const bool allowHome : { false, true })
			{
				const std::string relative = Utils::FileSystem::createRelativePath(path, folder, allowHome);
				CHECK(Utils::FileSystem::resolveRelativePath(relative, folder, allowHome) == path, relative + "|" + folder);
			}
		}
	}

	void testNeighbour()
	{
		const std::string path = "/home/me/ROMs/gba/images/x.png";
		CHECK(Utils::FileSystem::createRelativePath(path, "/home/me/ROMs/gb", true) == "~/ROMs/gba/images/x.png", path);
		CHECK(Utils::FileSystem::getCanonicalPath("/../a") == "/a", "/../a");
		CHECK(Utils::FileSystem::getExtension("").empty(), "");

		std::string deep;
		for (int i = 0; i < 3000; ++i)
			deep += "/a";
		CHECK(Utils::FileSystem::getCanonicalPath(deep + "/../b") == deep.substr(2) + "/b", "deep");
	}
}

int main()
{
	for (int i = 0; i < 300000; ++i)
	{
		const std::string path = randomPath(10);
		testParts(path);
		testCanonical(path);
		testPair(path, i % 3 ? STARTS[generator() % STARTS.size()] : randomPath(4));
		if (path.size() > 1)
			testPair(path, path.substr(0, 1 + generator() % path.size()));   // the start of the path
	}
	CHECK(compared > 100000 && missed > 1000, std::to_string(compared) + ", " + std::to_string(missed));
	testRoundTrip();
	testNeighbour();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
