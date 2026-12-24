// The files that must not be lost, on a disk that is full: the old one stays whole until the new one is
// complete. Built with -DES_TESTS=ON, run with ctest.

#include "Paths.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/XmlFile.h"

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/resource.h>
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

	// No file can be larger than this while it lives, as on a disk that is almost full
	class FullDisk
	{
	  public:
		explicit FullDisk(rlim_t size)
		{
			std::signal(SIGXFSZ, SIG_IGN);
			getrlimit(RLIMIT_FSIZE, &mOld);
			const rlimit limit{ size, mOld.rlim_max };
			setrlimit(RLIMIT_FSIZE, &limit);
		}
		~FullDisk()
		{
			setrlimit(RLIMIT_FSIZE, &mOld);
		}
		FullDisk(const FullDisk&) = delete;
		FullDisk& operator=(const FullDisk&) = delete;

	  private:
		rlimit mOld{};
	};

	unsigned rightsOf(const fs::path& path)
	{
		struct stat info{};
		return stat(path.c_str(), &info) == 0 ? info.st_mode & 0777U : 0U;
	}

	void testReplace(const fs::path& root)
	{
		using Utils::FileSystem::FileKind;
		using Utils::FileSystem::replaceFile;
		const fs::path file = root / "settings.cfg";
		const fs::path link = root / "settings-link.cfg";
		const std::string large(100000, 'x');

		CHECK(replaceFile(file.string(), "one") && read(file) == "one");
		fs::permissions(file, fs::perms(0640));
		fs::create_symlink(file, link);
		write(root / "settings.cfg.tmp", "left by a crash");
		CHECK(replaceFile(link.string(), "two") && read(file) == "two");
		CHECK(fs::is_symlink(link) && rightsOf(file) == 0640 && !isThere(root / "settings.cfg.tmp"));
		CHECK(!replaceFile((root / "none/settings.cfg").string(), "one"));

		for (const FileKind kind : { FileKind::Usual, FileKind::Private, FileKind::Temporary })
		{
			const FullDisk full(1000);
			CHECK(!replaceFile(file.string(), large, kind));
			CHECK(read(file) == "two" && !isThere(root / "settings.cfg.tmp"));
		}

		CHECK(replaceFile(file.string(), large, FileKind::Private) && read(file) == large && rightsOf(file) == 0600);
	}

	void testXml(const fs::path& root)
	{
		pugi::xml_document document;
		for (int i = 0; i < 1000; ++i)
			document.append_child("game").append_child("path").text().set("./a & b.zip");

		const fs::path usual = root / "usual.xml";
		const fs::path safe = root / "safe.xml";
		CHECK(document.save_file(usual.c_str()));
		CHECK(Utils::FileSystem::replaceXml(safe.string(), document) && read(safe) == read(usual));

		const std::string before = read(safe);
		const FullDisk full(1000);
		document.append_child("game");
		CHECK(!Utils::FileSystem::replaceXml(safe.string(), document) && read(safe) == before);
	}

	void testCopies(const fs::path& root)
	{
		const fs::path file = root / "gamelist.xml";
		const fs::path copy = root / "gamelist.xml.damaged";
		const std::string large(100000, 'x');

		write(file, "");
		CHECK(Utils::FileSystem::keepDamagedFile(file.string()) && !isThere(copy));   // nothing to lose
		write(file, large);
		CHECK(Utils::FileSystem::keepDamagedFile(file.string()) && read(copy) == large && read(file) == large);

		// what was kept before stays if there is no room for another copy
		write(file, large + "y");
		{
			const FullDisk full(1000);
			CHECK(!Utils::FileSystem::copyFile(file.string(), (root / "copy.xml").string()));
			CHECK(!Utils::FileSystem::keepDamagedFile(file.string()));
		}
		CHECK(read(copy) == large && read(file) == large + "y");
		CHECK(!Utils::FileSystem::keepDamagedFile((root / "none").string()));
		CHECK(Utils::FileSystem::copyFile(file.string(), (root / "copy.xml").string()) && read(root / "copy.xml") == large + "y");
	}
}   // namespace

int main()
{
	const fs::path root = fs::temp_directory_path() / ("es-full-disk-tests-" + std::to_string(getpid()));
	fs::create_directories(root);
	testReplace(root);
	testXml(root);
	testCopies(root);
	fs::remove_all(root);

	if (failures == 0)
		std::puts("all tests passed");

	return failures == 0 ? 0 : 1;
}
