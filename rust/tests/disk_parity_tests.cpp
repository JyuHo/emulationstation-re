// Compares what Utils::FileSystem tells of the disk, with its cache in Rust, with the C++ code it replaced
// (reference/). Both caches see the same questions and the same changes. Built with -DES_TESTS=ON, run with ctest,
// once with the cache and once without it.

#include "reference/FileSystemDisk.h"
#include "utils/FileSystemUtil.h"
#include "Paths.h"
#include "Settings.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <thread>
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

	std::atomic<int> failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))
#define SAME(call, text) CHECK(New::call == Old::call, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced
	std::string folder;

	const std::string& pick(const std::vector<std::string>& list)
	{
		return list[generator() % list.size()];
	}

	// Few names, so the paths meet often
	std::string randomPath()
	{
		static const std::vector<std::string> NAMES = { "a", "b", "images", ".hidden", "Game \xFF.png", "\xC3\xA9" };
		std::string path = folder;
		for (size_t count = 1 + generator() % 3; count > 0; --count)
			path += "/" + pick(NAMES);

		return path;
	}

	// As ES is told, or not, of the changes
	void changeDisk()
	{
		const std::string path = randomPath();
		std::error_code error;
		switch (generator() % 5)
		{
		case 0:
			fs::create_directories(path, error);
			break;
		case 1:
			std::ofstream(path) << "content";
			break;
		case 2:
			fs::remove_all(path, error);
			break;
		case 3:
			fs::create_symlink(randomPath(), path, error);
			break;
		default:
			fs::create_symlink(pick({ "a", "images", "none" }), path, error);
			break;
		}
		if (generator() % 2)
		{
			New::FileSystemCache::reset(path);
			Old::forget(path);
		}
	}

	bool operator==(const New::fileList& a, const New::fileList& b)
	{
		return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const auto& x, const auto& y)
		    { return x.path == y.path && x.hidden == y.hidden && x.directory == y.directory; });
	}

	void ask()
	{
		std::string path = generator() % 10 ? randomPath() : folder;
		if (generator() % 8 == 0)
			path.insert(path.rfind('/'), "/");

		switch (generator() % 9)
		{
		case 0:
			SAME(exists(path), path);
			break;
		case 1:
			SAME(exists(path, false), path);
			break;
		case 2:
			SAME(isDirectory(path), path);
			break;
		case 3:
			SAME(isRegularFile(path), path);
			break;
		case 4:
			SAME(isSymlink(path), path);
			break;
		case 5:
			SAME(isHidden(path), path);
			SAME(exists(path), path);   // the old isHidden always kept the answer of the disk, the new one only if needed
			break;
		case 6:
			SAME(getDirContent(path, false, false), path);
			SAME(getDirContent(path, false, true), path);
			break;
		case 7:
			CHECK(New::getDirectoryFiles(path) == Old::getDirectoryFiles(path), path);
			break;
		default:
			SAME(getDirContent(path, true, true), path);
			SAME(getDirContent(path, true, false), path);
			break;
		}
	}

	// The old code followed the links to a folder that contains them, up to 40 times
	bool hasLoop()
	{
		std::error_code error;
		size_t count = 0;
		for (auto it = fs::recursive_directory_iterator(folder, fs::directory_options::follow_directory_symlink, error); !error && it != fs::recursive_directory_iterator(); it.increment(error))
		{
			if (++count > 300)   // links to links make huge trees
				return true;
			if (!it->is_symlink() || !it->is_directory(error))
				continue;

			const std::string target = fs::canonical(it->path(), error).string() + "/";
			if ((fs::canonical(it->path().parent_path(), error).string() + "/").starts_with(target))
				return true;
		}
		return static_cast<bool>(error);
	}

	void removeLoops()
	{
		if (!hasLoop())
			return;

		fs::remove_all(folder);
		fs::create_directories(folder);
		New::FileSystemCache::reset();
		Old::forgetAll();
	}

	void testQuestions(int count)
	{
		for (int i = 0; i < count; ++i)
		{
			for (int changes = generator() % 3; changes > 0; --changes)
				changeDisk();

			removeLoops();
			for (int j = 0; j < 6; ++j)
				ask();

			if (i % 50 == 0)
			{
				New::FileSystemCache::reset();
				Old::forgetAll();
			}
		}
	}

	void testSpecialPaths()
	{
		for (const std::string path : { "", "/none", "/proc", "/dev", "/proc/self/exe", "relative" })
		{
			SAME(exists(path), path);
			SAME(isDirectory(path), path);
			SAME(isRegularFile(path), path);
			SAME(isHidden(path), path);
		}

		// what the old code did wrong
		CHECK(New::exists("/", false) && New::exists("/") && New::isDirectory("/"), "/");
		CHECK(!New::isRegularFile("/dev/null") && New::exists("/dev/null"), "/dev/null");
		fs::create_directories(folder + "/listed/sub");
		New::FileSystemCache::reset();
		New::getDirectoryFiles(folder + "/listed");
		CHECK(New::exists(folder + "/listed/"), "listed/");
		CHECK(New::isDirectory(folder + "/listed/sub/"), "sub/");
	}

	void testLinks()
	{
		const std::string links = folder + "/links";
		fs::create_directories(links + "/a/b");
		fs::create_directories(links + "/c");
		fs::create_symlink("..", links + "/a/b/loop");
		fs::create_symlink("a/b", links + "/link");
		New::FileSystemCache::reset();
		CHECK(New::getDirContent(links, true).size() == 8, links);   // the last ones: link/loop, link/loop/b, link/loop/b/loop

		// "../c" is next to the folder the link is really in
		fs::create_symlink("../c", links + "/a/near");
		fs::create_directories(links + "/a/c");
		fs::create_symlink("../a", links + "/c/a");
		New::FileSystemCache::reset();
		New::getDirContent(links + "/c/a");
		CHECK(New::isDirectory(links + "/c/a/near"), links);
	}

	// The old cache could tell that a file was missing while another thread listed its folder
	void testThreads()
	{
		const std::string images = folder + "/thread/images";
		fs::create_directories(images);
		std::vector<std::string> files;
		for (int i = 0; i < 200; ++i)
		{
			files.push_back(images + "/" + std::to_string(i));
			std::ofstream(files.back()) << "content";
		}

		std::atomic<bool> done = false;
		std::vector<std::thread> threads;
		for (int i = 0; i < 3; ++i)
			threads.emplace_back([&]
			    {
				while (!done)
					for (const auto& file : files)
						CHECK(New::exists(file) && !New::exists(file + "x"), file); });

		for (int i = 0; i < 300; ++i)
		{
			New::FileSystemCache::reset();
			CHECK(New::getDirContent(images).size() == files.size(), images);
		}
		done = true;
		for (auto& thread : threads)
			thread.join();
	}
}

int main()
{
	const std::string base = (fs::temp_directory_path() / ("es-disk-parity-" + std::to_string(getpid()))).string();
	folder = base + "/disk";
	fs::create_directories(folder);
	testQuestions(6000);
	testSpecialPaths();
	testLinks();
	testThreads();
	fs::remove_all(base);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures.load());

	return failures == 0 ? 0 : 1;
}
