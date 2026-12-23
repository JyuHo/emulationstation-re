// Files that must survive: what the links of a deleted folder lead to, and a file whose replacement fails.
// Built with -DES_TESTS=ON, run with ctest.

#include "Paths.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = true;

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

namespace
{
	int failures = 0;

	void check(int line, bool result, const char* text)
	{
		if (!result)
		{
			++failures;
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, line, text);
		}
	}

#define CHECK(x) check(__LINE__, (x), #x)

	void write(const fs::path& path, const std::string& text)
	{
		std::ofstream(path) << text;
	}

	std::string read(const fs::path& path)
	{
		std::ifstream file(path);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	bool isThere(const fs::path& path)
	{
		return fs::exists(fs::symlink_status(path));
	}

	// A folder with files, a hidden one, folders, and links to the ROMs
	void fill(const fs::path& folder, const fs::path& roms)
	{
		fs::create_directories(folder / "sub/deep");
		fs::create_directories(folder / "empty");
		fs::create_directories(roms / "sub");
		write(folder / "a.txt", "a");
		write(folder / ".hidden", "b");
		write(folder / "sub/deep/c.txt", "c");
		write(roms / "game.zip", "rom");
		write(roms / "sub/other.zip", "rom");
		fs::create_directory_symlink(roms, folder / "roms");
		fs::create_directory_symlink(roms, folder / "sub/deep/roms");
		fs::create_symlink(roms / "game.zip", folder / "game.zip");
		fs::create_symlink(folder / "none", folder / "broken");
		fs::create_directory_symlink(folder, folder / "sub/loop");
	}

	void testDelete(const fs::path& root)
	{
		const fs::path folder = root / "folder";
		const fs::path roms = root / "roms";
		const auto romsAreThere = [&roms]
		{ return read(roms / "game.zip") == "rom" && read(roms / "sub/other.zip") == "rom"; };

		fill(folder, roms);
		Utils::FileSystem::deleteDirectoryFiles(folder.string());
		CHECK(romsAreThere());
		CHECK(isThere(folder) && fs::is_empty(folder));

		fill(folder, roms);
		CHECK(Utils::FileSystem::exists((folder / "a.txt").string()));   // now in the cache
		Utils::FileSystem::deleteDirectoryFiles(folder.string() + "/", true);
		CHECK(romsAreThere());
		CHECK(!isThere(folder));
		CHECK(!Utils::FileSystem::exists((folder / "a.txt").string()));

		// a link is removed alone, a file is not a folder, and a missing folder is not an error
		const fs::path link = root / "link";
		fs::create_directory_symlink(roms, link);
		Utils::FileSystem::deleteDirectoryFiles(link.string(), true);
		CHECK(romsAreThere() && !isThere(link));
		Utils::FileSystem::deleteDirectoryFiles((roms / "game.zip").string(), true);
		CHECK(romsAreThere());
		Utils::FileSystem::deleteDirectoryFiles((root / "none").string(), true);
	}

	void testRename(const fs::path& root)
	{
		const auto rename = [](const fs::path& from, const fs::path& to)
		{ return Utils::FileSystem::renameFile(from.string(), to.string(), true); };
		const fs::path from = root / "new.txt";
		const fs::path to = root / "save.txt";

		write(from, "new");
		write(to, "old");
		CHECK(rename(from, to) && read(to) == "new" && !isThere(from));

		// the same file, and one that is missing
		CHECK(rename(to, to) && read(to) == "new");
		CHECK(rename(from, to) && read(to) == "new");

		// a folder cannot be renamed into itself, nor take the place of one that is not empty
		fs::create_directories(root / "folder/full");
		write(root / "folder/full/a", "a");
		CHECK(!rename(root / "folder", root / "folder/full/b"));
		fs::create_directories(root / "other");
		write(root / "other/b", "b");
		CHECK(!rename(root / "folder", root / "other") && read(root / "other/b") == "b");
		CHECK(!rename(to, root / "other") && read(to) == "new" && read(root / "other/b") == "b");

		// as before, a file takes the place of an empty folder, and a folder the one of a file
		fs::create_directories(root / "empty");
		CHECK(rename(to, root / "empty") && read(root / "empty") == "new");
		CHECK(rename(root / "folder", root / "empty") && read(root / "empty/full/a") == "a");
	}

	// Another disk, where a file cannot be renamed: the target must stay
	void testOtherDisk(const fs::path& root)
	{
		const fs::path other = "/dev/shm/es-replace-tests-" + std::to_string(getpid());
		struct stat here{};
		struct stat there{};
		if (stat(root.c_str(), &here) != 0 || stat("/dev/shm", &there) != 0 || here.st_dev == there.st_dev || access("/dev/shm", W_OK) != 0)
		{
			std::puts("no other disk to test with");
			return;
		}

		write(other, "new");
		write(root / "save.txt", "old");
		CHECK(!Utils::FileSystem::renameFile(other.string(), (root / "save.txt").string(), true));
		CHECK(read(root / "save.txt") == "old" && read(other) == "new");
		fs::remove(other);
	}
}   // namespace

int main(int argc, char** argv)
{
	// in the build folder rather than in /tmp, that can be the same disk as /dev/shm
	const fs::path root = fs::absolute(argv[0]).parent_path() / ("es-replace-tests-" + std::to_string(getpid()));
	fs::create_directories(root);
	testDelete(root);
	fs::remove_all(root);
	fs::create_directories(root);
	testRename(root);
	testOtherDisk(root);
	fs::remove_all(root);

	if (failures == 0)
		std::puts("all tests passed");

	return failures == 0 ? 0 : 1;
}
