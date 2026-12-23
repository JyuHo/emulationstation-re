// Compares the files that Utils::FileSystem creates, renames and removes in Rust with the C++ code it replaced
// (reference/): each one works in its own copy of a folder. Built with -DES_TESTS=ON, run with ctest.

#include "reference/FileSystemChange.h"
#include "reference/FileSystemDisk.h"
#include "reference/FileSystemFiles.h"
#include "utils/FileSystemUtil.h"
#include "Paths.h"
#include "Settings.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// What Utils::FileSystem needs from the rest of ES
bool Settings::_ClockMode12 = false;
bool Settings::_UseFileCache = std::getenv("ES_TEST_NO_CACHE") == nullptr;
Paths* Paths::_instance = nullptr;
Paths::Paths() {}

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

namespace
{
	namespace fs = std::filesystem;
	namespace New = Utils::FileSystem;
	namespace Old = Reference::FileSystem;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced
	std::string base;
	std::string newRoot;
	std::string oldRoot;

	std::string randomPath()
	{
		static const std::vector<std::string> NAMES = { "a", "b", "images", ".hidden", "Game \xFF.png" };
		std::string path;
		for (size_t count = 1 + generator() % 4; count > 0; --count)
			path += (generator() % 20 ? "/" : "//") + NAMES[generator() % NAMES.size()];

		return generator() % 10 ? path : path + "/";
	}

	// The old renameFile lost the target when a file was given with a '/' at its end
	std::string clean(const std::string& path)
	{
		return path.substr(0, path.find_last_not_of('/') + 1);
	}

	std::string readFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	// The paths of a folder, with their kinds, rights and contents
	std::map<std::string, std::string> snapshot(const std::string& root)
	{
		std::map<std::string, std::string> files;
		for (const auto& entry : fs::recursive_directory_iterator(root))
		{
			struct stat info{};
			lstat(entry.path().c_str(), &info);
			const std::string content = entry.is_symlink() ? fs::read_symlink(entry.path()).string() : (entry.is_directory() ? "" : readFile(entry.path()));
			files[entry.path().string().substr(root.size())] = std::to_string(info.st_mode) + " " + content;
		}
		return files;
	}

	void write(const std::string& path, const std::string& content)
	{
		std::error_code error;
		if (fs::is_directory(newRoot + path, error) || !fs::is_directory(fs::path(newRoot + path).parent_path(), error))
			return;

		New::writeAllText(newRoot + path, content);
		std::ofstream(oldRoot + path) << content;
		Old::forget(oldRoot + path);
	}

	void change(int number)
	{
		const std::string path = randomPath();
		const std::string other = randomPath();
		const std::string text = path + " " + other;
		switch (generator() % 8)
		{
		case 0:
		case 1:
			CHECK(New::createDirectory(newRoot + path) == Old::createDirectory(oldRoot + path), text);
			break;
		case 2:
		case 3:
			write(path, std::to_string(number));
			break;
		case 4:
			CHECK(New::removeFile(newRoot + path) == Old::removeFile(oldRoot + path), text);
			break;
		case 5:
			CHECK(New::removeDirectory(newRoot + path) == Old::removeDirectory(oldRoot + path), text);
			break;
		case 6:
		{
			// The old code lost the target when the renaming was not possible, and a file renamed as itself
			std::error_code error;
			const fs::path from = fs::path(newRoot + path).lexically_normal();
			const fs::path to = fs::path(newRoot + other).lexically_normal();
			const std::string folder = from.string() + "/";
			if (fs::equivalent(from, to, error) || to.string().starts_with(folder))
				break;

			const bool overwrite = generator() % 2 == 0;
			CHECK(New::renameFile(newRoot + path, newRoot + other, overwrite) == Old::renameFile(clean(oldRoot + path), clean(oldRoot + other), overwrite), text);
			Old::forgetAll();   // the old cache kept what was in a renamed folder
			break;
		}
		default:
			if (generator() % 3 == 0)
			{
				const bool itself = generator() % 2 == 0;
				New::deleteDirectoryFiles(newRoot + path, itself);
				Old::deleteDirectoryFiles(oldRoot + path, itself);
			}
			else if (fs::is_regular_file(newRoot + path) && !fs::is_directory(newRoot + other))
			{
				CHECK(New::copyFile(newRoot + path, newRoot + other) == Old::copyFile(oldRoot + path, oldRoot + other), text);
				Old::forgetAll();   // the reference of copyFile has no cache
			}
			break;
		}
	}

	void testChanges()
	{
		for (int i = 0; i < 6000; ++i)
		{
			change(i);
			if (i % 10 == 0)
				CHECK(snapshot(newRoot) == snapshot(oldRoot), "step " + std::to_string(i));

			// the cache knows all the changes
			for (int j = 0; j < 4; ++j)
			{
				const std::string path = newRoot + randomPath();
				const std::string real = clean(path);
				std::error_code error;
				CHECK(New::exists(path) == fs::exists(real, error), path);
				CHECK(New::isDirectory(path) == fs::is_directory(real, error), path);
				if (j == 0)
					New::getDirContent(path);
			}
		}
	}

	// The old code removed what was behind the links
	void testLinks()
	{
		const std::string games = base + "/games";
		const std::string theme = base + "/theme";
		for (const bool itself : { true, false })
		{
			fs::create_directories(games + "/sub");
			fs::create_directories(theme + "/folder");
			New::writeAllText(games + "/game", "content");
			New::writeAllText(games + "/sub/game", "content");
			fs::create_symlink("../games", theme + "/link");
			fs::create_symlink(games + "/game", theme + "/folder/file");
			fs::create_symlink("nothing", theme + "/broken");
			New::FileSystemCache::reset();
			New::getDirContent(theme, true);

			New::deleteDirectoryFiles(theme, itself);
			CHECK(readFile(games + "/game") == "content" && readFile(games + "/sub/game") == "content", theme);
			CHECK(New::exists(theme) != itself && fs::exists(theme) != itself, theme);
			CHECK(itself || fs::is_empty(theme), theme);
		}

		fs::create_symlink("games", base + "/link");
		New::FileSystemCache::reset();
		CHECK(New::removeFile(base + "/link") && !fs::is_symlink(base + "/link"), base);
		fs::create_symlink("games", base + "/link");
		New::deleteDirectoryFiles(base + "/link", true);
		CHECK(!fs::is_symlink(base + "/link") && readFile(games + "/game") == "content", base);
	}

	void testRename()
	{
		const std::string file = base + "/file";
		New::writeAllText(file, "content");
		CHECK(New::renameFile(file, file) && readFile(file) == "content", file);
		CHECK(!New::renameFile(base + "/games", base + "/games/sub/x"), file);

		New::writeAllText(base + "/target", "old");
		CHECK(New::renameFile(file, base + "/target/") && readFile(base + "/target") == "content", file);
		CHECK(New::renameFile(base + "/target", file) && !New::exists(base + "/target"), file);

		// to another disk: the renaming fails, and the file that is there stays
		const std::string other = "/dev/shm/es-change-" + std::to_string(getpid());
		struct stat a{};
		struct stat b{};
		if (stat("/dev/shm", &a) == 0 && stat(base.c_str(), &b) == 0 && a.st_dev != b.st_dev)
		{
			New::writeAllText(other, "kept");
			CHECK(!New::renameFile(file, other) && readFile(other) == "kept" && readFile(file) == "content", other);
			CHECK(New::copyFile(file, other) && readFile(other) == "content", other);
			CHECK(New::removeFile(other) && !fs::exists(other), other);
		}
	}

	void testFiles()
	{
		for (const std::string name : { "a.jpg", "a.PNG", "a.jpeg", "a.gif", "a.webp", "a.svg", "a.SvG", "a.mp4", "a.avi", "a.mkv", "a.webm", "a.mp3", "a.wav", "a.ogg", "a.flac", "a.mod", "a.xm", "a.stm", "a.s3m", "a.far", "a.it", "a.669", "a.mtm", "a.opus", "", "png", ".png", "a.", "a.txt", "a.png/b", "a.png.zip", "a.jpgx" })
		{
			CHECK(New::isImage(name) == Old::isImage(name), name);
			CHECK(New::isVideo(name) == Old::isVideo(name), name);
			CHECK(New::isAudio(name) == Old::isAudio(name), name);
			CHECK(New::isSVG(name) == Old::isSVG(name), name);
		}
		for (const size_t size : { 0, 1, 64, 65535, 65536, 65537, 3000000 })
		{
			const std::string file = base + "/data";
			New::writeAllText(file, std::string(size, 'x'));
			CHECK(New::getFileMd5(file) == Old::getFileMd5(file) && !New::getFileMd5(file).empty(), std::to_string(size));
		}
		CHECK(New::getFileMd5(base + "/none").empty() && New::getFileMd5(base).empty(), base);
	}
}

int main()
{
	base = (fs::temp_directory_path() / ("es-change-parity-" + std::to_string(getpid()))).string();
	newRoot = base + "/new";
	oldRoot = base + "/old";
	fs::create_directories(newRoot);
	fs::create_directories(oldRoot);
	testChanges();
	testLinks();
	testRename();
	testFiles();
	fs::remove_all(base);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
