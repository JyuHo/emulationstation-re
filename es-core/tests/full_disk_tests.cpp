// The files that must not be lost, on a disk that is full: the old one stays whole until the new one is
// complete. Built with -DES_TESTS=ON, run with ctest.

#include "Paths.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/XmlDocument.h"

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

	bool replaceFile(const fs::path& path, const std::string& text)
	{
		return es_file_replace(Utils::RustText::view(path.native()), Utils::RustText::view(text)) == 0;
	}

	void testReplace(const fs::path& root)
	{
		const fs::path file = root / "collection.cfg";
		const fs::path link = root / "collection-link.cfg";
		const std::string large(100000, 'x');

		CHECK(replaceFile(file, "one") && read(file) == "one");
		fs::permissions(file, fs::perms(0640));
		fs::create_symlink(file, link);
		write(root / "collection.cfg.tmp", "left by a crash");
		CHECK(replaceFile(link, "two") && read(file) == "two");
		CHECK(fs::is_symlink(link) && rightsOf(file) == 0640 && !isThere(root / "collection.cfg.tmp"));
		CHECK(!replaceFile(root / "none/collection.cfg", "one"));

		{
			const FullDisk full(1000);
			CHECK(!replaceFile(file, large));
			CHECK(read(file) == "two" && !isThere(root / "collection.cfg.tmp"));
		}
		CHECK(replaceFile(file, large) && read(file) == large);
	}

	void testSettings(const fs::path& root)
	{
		const fs::path file = root / "es_settings.cfg";
		const std::string name = "Name";
		EsSettings* settings = es_settings_new(0);
		const auto save = [&](const std::string& value)
		{
			const EsSetting setting{ Utils::RustText::view(name), Utils::RustText::view(value), 0.0, ES_SETTING_TEXT };
			es_settings_set(settings, &setting);
			return es_settings_save(settings, Utils::RustText::view(file.native()));
		};

		CHECK(save("one") == ES_SETTINGS_SAVED && rightsOf(file) == 0600);
		const std::string before = read(file);
		const FullDisk full(1000);
		CHECK(save(std::string(100000, 'x')) == ES_SETTINGS_FAILED && read(file) == before && !isThere(root / "es_settings.cfg.tmp"));
		es_settings_free(settings);
	}

	// ES keeps what it knows of the disk: a file that was missing is there once it is written
	void testKnownFiles(const fs::path& root)
	{
		const std::string xml = root / "known.xml", list = root / "known.cfg";
		CHECK(Utils::FileSystem::getDirContent(root.native()).size() < 100);   // the folder is known too
		CHECK(!Utils::FileSystem::exists(xml) && !Utils::FileSystem::exists(list));

		Utils::Xml::Document document;
		document.root().appendChild("filter");
		CHECK(document.save(xml) && Utils::FileSystem::exists(xml));
		CHECK(replaceFile(list, "one") && Utils::FileSystem::exists(list));
	}

	void testXml(const fs::path& root)
	{
		Utils::Xml::Document document;
		for (int i = 0; i < 1000; ++i)
			document.root().appendChild("game").addAttribute("path", "./a & b.zip");

		const fs::path file = root / "gamelist-full.xml";
		write(file, "old");
		for (const bool isTemporary : { false, true })
		{
			const FullDisk full(1000);
			CHECK(!document.save(file.string(), isTemporary) && read(file) == "old");
		}
		CHECK(document.save(file.string()) && read(file).size() > 1000);
	}

	void testCopies(const fs::path& root)
	{
		const fs::path file = root / "gamelist.xml";
		const fs::path copy = root / "copy.xml";
		const std::string large(100000, 'x');

		write(file, large);
		{
			const FullDisk full(1000);
			CHECK(!Utils::FileSystem::copyFile(file.string(), copy.string()));
		}
		CHECK(read(file) == large);
		CHECK(Utils::FileSystem::copyFile(file.string(), copy.string()) && read(copy) == large);
	}
}   // namespace

int main()
{
	const fs::path root = fs::temp_directory_path() / ("es-full-disk-tests-" + std::to_string(getpid()));
	fs::create_directories(root);
	testReplace(root);
	testSettings(root);
	testKnownFiles(root);
	testXml(root);
	testCopies(root);
	fs::remove_all(root);

	if (failures == 0)
		std::puts("all tests passed");

	return failures == 0 ? 0 : 1;
}
