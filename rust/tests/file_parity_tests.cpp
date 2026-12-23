// Compares the files read and copied in Rust, through Utils::FileSystem, with the C++ code they replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/FileSystemFiles.h"
#include "utils/FileSystemUtil.h"
#include "Paths.h"
#include "Settings.h"

#include <cstdio>
#include <filesystem>
#include <random>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// What Utils::FileSystem needs from the rest of ES
bool Settings::_ClockMode12 = false;
bool Settings::_UseFileCache = true;
Paths* Paths::_instance = nullptr;
Paths::Paths() {}

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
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

	std::mt19937_64 generator(20261227);   // always the same data, so a failure can be reproduced
	std::string folder;

	// The old functions read nothing in a file of one or two bytes
	void testFile(const std::string& path, const std::string& content, bool isShort)
	{
		const std::string name = path + "\", " + std::to_string(content.size()) + " bytes";
		if (isShort)
		{
			CHECK(Utils::FileSystem::readAllText(path) == content, name);
			CHECK(Reference::FileSystem::readAllText(path).empty(), name);
		}
		else
		{
			SAME(readAllText(path), name);
			SAME(readAllLines(path), name);
		}
		SAME(readAllBytes(path), name);
		SAME(getFileCrc32(path), name);
		SAME(getFileSize(path), name);
	}

	void write(const std::string& path, const std::string& content)
	{
		Utils::FileSystem::writeAllText(path, content);
		FILE* file = std::fopen(path.c_str(), "rb");
		CHECK(file != nullptr, path);
		if (file == nullptr)
			return;

		std::string written(content.size() + 1, '\0');
		written.resize(std::fread(written.data(), 1, written.size(), file));
		std::fclose(file);
		CHECK(written == content, path);
	}

	void testCopy(const std::string& path, const std::string& content)
	{
		const std::string copy = folder + "/new/folder/copy";
		const std::string oldCopy = folder + "/old/folder/copy";
		CHECK(Utils::FileSystem::copyFile(path, copy) == Reference::FileSystem::copyFile(path, oldCopy), path);
		CHECK(std::filesystem::file_size(copy) == content.size(), path);
		CHECK(Reference::FileSystem::readAllBytes(copy) == Reference::FileSystem::readAllBytes(oldCopy), path);

		struct stat a{};
		struct stat b{};
		CHECK(stat(copy.c_str(), &a) == 0 && stat(oldCopy.c_str(), &b) == 0 && a.st_mode == b.st_mode, path);
	}

	void testContents()
	{
		const std::vector<std::string> pieces = { "\n", "\r\n", "a", "text", " ", "\xEF\xBB\xBF", "\xEF", "\xC3\xA9", "\xFF", std::string(1, '\0') };
		const std::string path = folder + "/a \xFF file";
		for (int i = 0; i < 3000; ++i)
		{
			std::string content = i % 5 ? "" : "\xEF\xBB\xBF";
			for (size_t count = generator() % 12; count > 0; --count)
				content += pieces[generator() % pieces.size()];

			write(path, content);
			testFile(path, content, content.size() == 1 || content.size() == 2);
			if (i % 10 == 0)
				testCopy(path, content);
		}

		// larger than the pieces files are read in, and than the part the CRC looks at
		for (const size_t size : { 4095, 4096, 4097, 1048576, 1048577, 3000001, 67108864, 67108865 })
		{
			std::string content(size, '\0');
			for (size_t i = 0; i < size; i += 1 + generator() % 13)
				content[i] = static_cast<char>(generator());

			write(path, content);
			testFile(path, content, false);
			testCopy(path, content);
		}
	}

	void testSpecialFiles()
	{
		for (const std::string path : { folder, folder + "/none", std::string(), std::string("/dev/null"), std::string("/proc/self/environ"), std::string("/proc/version") })
			testFile(path, "", false);

		const std::string file = folder + "/file";
		const std::string link = folder + "/link";
		write(file, "content");
		CHECK(symlink(file.c_str(), link.c_str()) == 0, link);
		testFile(link, "content", false);

		struct stat info{};
		CHECK(stat(file.c_str(), &info) == 0, file);
		CHECK(Utils::FileSystem::getFileModificationDate(link).getTime() == info.st_mtime, link);
		CHECK(Utils::FileSystem::getFileCreationDate(file).getTime() == info.st_ctime, file);
		CHECK(Utils::FileSystem::getFileCreationDate(folder + "/none").getTime() == 0, file);

		// what the old code did wrong
		CHECK(Utils::FileSystem::copyFile(file, link), link);
		CHECK(Utils::FileSystem::readAllText(file) == "content", file);
		CHECK(!Utils::FileSystem::copyFile(folder, file), folder);
		CHECK(Utils::FileSystem::readAllText(file) == "content", file);
		if (std::filesystem::exists("/dev/full"))
			CHECK(!Utils::FileSystem::copyFile(file, "/dev/full"), "/dev/full");

		CHECK(Utils::FileSystem::copyFile(folder + "/none", file), file);
		CHECK(!Utils::FileSystem::copyFile(file, "/proc/none"), "/proc/none");
	}

	void testSizes()
	{
		for (int i = 0; i < 200000; ++i)
		{
			const unsigned long size = (generator() >> 24) >> (i % 40);   // from a PB on, the old code read past its table
			SAME(kiloBytesToString(size), std::to_string(size));
			SAME(megaBytesToString(size >> 10), std::to_string(size));
		}
	}
}

int main()
{
	folder = (std::filesystem::temp_directory_path() / ("es-file-parity-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testContents();
	testSpecialFiles();
	testSizes();
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
