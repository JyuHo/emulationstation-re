// Compares the resource manager logic, now in Rust, with the C++ ResourceManager it replaced
// (reference/OldResourceManager.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldResourceManager.h"

#include "es_rust_resource_manager.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	std::string escaped(const std::string& value)
	{
		std::string out;
		for (unsigned char byte : value)
		{
			if (byte >= 32 && byte < 127 && byte != '\\')
				out.push_back(static_cast<char>(byte));
			else
			{
				char buffer[8];
				snprintf(buffer, sizeof(buffer), "\\x%02x", byte);
				out += buffer;
			}
		}
		return out;
	}

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	template <typename T>
	T pick(const std::vector<T>& values)
	{
		return values[static_cast<size_t>(below(static_cast<int>(values.size())))];
	}

	std::string randomBytes()
	{
		const int length = below(24);
		std::string bytes;
		for (int i = 0; i < length; ++i)
			bytes.push_back(static_cast<char>(below(256)));
		return bytes;
	}

	std::string nullName()
	{
		return std::string("nul\0name", 8);
	}

	struct Entry
	{
		enum class Kind
		{
			File,
			Directory,
			Unreadable
		};
		Kind kind = Kind::File;
		std::string bytes;
		std::string error;
	};

	struct World
	{
		std::string themeSet = "default";
		std::string userThemes = "/home/me/themes";
		std::string themes = "/usr/share/themes";
		std::string data = "/home/me/data";
		std::string emulationStation = "/app";
		std::string exe = "/app/bin";
		std::vector<std::string> systemData = { "/usr/share", "/usr/local/share" };
		std::string cwd = "/work";
		std::map<std::string, Entry> entries;

		void file(const std::string& path, const std::string& bytes)
		{
			entries[path] = { Entry::Kind::File, bytes, {} };
		}

		void folder(const std::string& path)
		{
			entries[path] = { Entry::Kind::Directory, {}, {} };
		}

		void unreadable(const std::string& path, const std::string& error)
		{
			entries[path] = { Entry::Kind::Unreadable, {}, error };
		}

		void erase(const std::string& path)
		{
			entries.erase(path);
		}

		bool isDirectory(const std::string& path) const
		{
			auto found = entries.find(path);
			return found != entries.end() && found->second.kind == Entry::Kind::Directory;
		}

		bool exists(const std::string& path) const
		{
			return entries.find(path) != entries.end();
		}

		bool readFile(const std::string& path, std::string& bytes, std::string& error) const
		{
			auto found = entries.find(path);
			if (found == entries.end())
			{
				error = "No such file or directory";
				return false;
			}
			if (found->second.kind == Entry::Kind::Directory)
			{
				error = "Invalid argument";
				return false;
			}
			if (found->second.kind == Entry::Kind::Unreadable)
			{
				error = found->second.error;
				return false;
			}
			bytes = found->second.bytes;
			return true;
		}

		std::string canonicalPath(const std::string& path) const
		{
			if (path.size() >= 2 && path[0] == ':' && path[1] == '/')
				return path;

			std::string clean;
			for (char c : path)
			{
				const char ch = c == '\\' ? '/' : c;
				if (ch == '/' && !clean.empty() && clean.back() == '/')
					continue;
				clean.push_back(ch);
			}
			if (clean.size() > 1 && clean.back() == '/')
				clean.pop_back();
			if (!clean.empty() && clean[0] != '/' && exists(path))
				clean = cwd + "/" + clean;
			return clean;
		}

		std::vector<std::string> roots() const
		{
			std::vector<std::string> all;
			for (const std::string& theme : themesList())
			{
				if (!userThemes.empty())
					all.push_back(userThemes + "/" + theme + "/resources");
				if (!themes.empty())
					all.push_back(themes + "/" + theme + "/resources");
			}
			all.push_back(data + "/resources");
			all.push_back(emulationStation + "/resources");
			all.push_back(exe + "/resources");
			for (const std::string& folder : systemData)
				all.push_back(folder + "/resources");
			all.push_back(cwd + "/resources");
			return all;
		}

		static const std::vector<std::string>& themesList()
		{
			static const std::vector<std::string> THEMES = {
				"default",
				"dark",
				"light",
				"",
				"th\xc3\xa8me",
				"with space",
				std::string("a\0b", 3),
			};
			return THEMES;
		}
	};

	const std::vector<std::string>& names()
	{
		static const std::vector<std::string> NAMES = {
			"icon.png",
			"anim.gif",
			"empty",
			"data.bin",
			"a,b.png",
			"a.gif,0",
			"sub/file.txt",
			"caf\xc3\xa9.png",
			"bad\xff.bin",
			nullName(),
			"with space",
			"x",
			"y",
			"a.gif",
		};
		return NAMES;
	}

	std::string randomTheme()
	{
		return pick(World::themesList());
	}

	void randomizePaths(World& world)
	{
		static const std::vector<std::string> USER_THEMES = { "/home/me/themes", "/themes", "", "/themes/" };
		static const std::vector<std::string> THEMES = { "/usr/share/themes", "/themes-ro", "" };
		static const std::vector<std::string> DATA = { "/home/me/data", "/data", "" };
		static const std::vector<std::string> ES = { "/app", "/opt/es", "" };
		static const std::vector<std::string> SYSTEM = { "/usr/share", "/usr/local/share", "/usr/share", "", "/opt/data" };
		static const std::vector<std::string> CWD = { "/work", "/home/me/data", "/usr/share", "", "/work/" };

		world.userThemes = pick(USER_THEMES);
		world.themes = pick(THEMES);
		world.data = pick(DATA);
		world.emulationStation = pick(ES);
		world.exe = yes() ? world.emulationStation : pick(ES);
		world.systemData.clear();
		for (int i = 0, count = below(static_cast<int>(SYSTEM.size()) + 1); i < count; ++i)
			world.systemData.push_back(pick(SYSTEM));
		world.cwd = pick(CWD);
	}

	std::string randomError()
	{
		static const std::vector<std::string> ERRORS = {
			"Permission denied",
			"Invalid argument",
			std::string("busy\0file", 9),
			"",
		};
		return pick(ERRORS);
	}

	void populateWorld(World& world)
	{
		for (const std::string& theme : World::themesList())
		{
			if (!world.userThemes.empty() && yes())
				world.folder(world.userThemes + "/" + theme + "/resources");
			if (!world.themes.empty() && yes())
				world.folder(world.themes + "/" + theme + "/resources");
		}

		for (const std::string& root : world.roots())
		{
			if (yes())
				world.folder(root);
			if (below(3) == 0)
				world.folder(root + "/");
			for (const std::string& name : names())
			{
				if (below(3) != 0)
					continue;
				if (name == "empty")
					world.file(root + "/" + name, "");
				else
					world.file(root + "/" + name, randomBytes());
			}
			if (yes())
				world.unreadable(root + "/denied", randomError());
		}

		static const std::vector<std::string> ABSOLUTE = {
			"/abs/pic.png",
			"/abs/anim.gif",
			"/abs/plain",
			"/abs/a,b.png",
			"/abs/empty",
			"/abs/denied",
		};
		for (const std::string& path : ABSOLUTE)
		{
			switch (below(4))
			{
			case 0:
				world.file(path, randomBytes());
				break;
			case 1:
				world.folder(path);
				break;
			case 2:
				world.unreadable(path, "Permission denied");
				break;
			default:
				world.erase(path);
				break;
			}
		}
		for (const char* path : { "relative/file", "relative/pic.png", "~/tilde", "a.gif", "a.b,c" })
		{
			if (yes())
				world.file(path, randomBytes());
			else
				world.erase(path);
		}
	}

	std::string randomPath()
	{
		static const std::vector<std::string> STARTS = { "", ":/", "/", "~/", "rel/", "a", ":", " ", "\xff", "./" };
		static const std::vector<std::string> PIECES = { "a", "b", "icon.png", "anim.gif", "0", "1", ",", ":", "/", ".", "..", "~", " ", "\xc3\xa9", "\xff", std::string(1, '\0') };
		std::string path = pick(STARTS);
		for (int count = below(5); count > 0; --count)
			path += pick(PIECES);
		return path;
	}

	std::vector<std::string> candidates(const World& world)
	{
		std::vector<std::string> paths;
		paths.reserve(128);
		for (const std::string& name : names())
		{
			paths.push_back(":/" + name);
			paths.push_back(":/" + name + ",0");
		}
		for (const std::string& root : world.roots())
			for (const std::string& name : names())
				paths.push_back(root + "/" + name);

		static const std::vector<std::string> FIXED = {
			":/",
			":/missing",
			":/denied",
			":/anim.gif",
			":/anim.gif,0",
			":/anim.gif,12,3",
			":/anim.gif,",
			":/absent.gif,0",
			":/a,b.png",
			":/a,b.png,1",
			":/a.gif,0",
			":",
			"",
			":x",
			"/",
			"//",
			"/abs/pic.png",
			"/abs//pic.png",
			"/abs/pic.png,0",
			"/abs/anim.gif,1,2",
			"/abs/missing",
			"/abs/",
			"relative/file",
			"relative/file,0",
			"relative/pic.png,1,2",
			"relative/missing",
			"~/tilde",
			"~/missing",
			"~",
			"./relative/file",
			"missing/rel",
			"a.gif,0",
			"a.b,c",
			"a,b.png,1",
		};
		paths.insert(paths.end(), FIXED.begin(), FIXED.end());
		for (int i = 0; i < 20; ++i)
			paths.push_back(randomPath());
		return paths;
	}

	void mutateWorld(World& world)
	{
		const std::vector<std::string> roots = world.roots();
		switch (below(5))
		{
		case 0:
			randomizePaths(world);
			populateWorld(world);
			break;
		case 1:
		{
			const std::string path = pick(roots) + "/" + pick(names());
			switch (below(4))
			{
			case 0:
				world.file(path, randomBytes());
				break;
			case 1:
				world.folder(path);
				break;
			case 2:
				world.unreadable(path, randomError());
				break;
			default:
				world.erase(path);
				break;
			}
			break;
		}
		case 2:
		{
			const std::string path = pick(roots);
			if (yes())
				world.folder(path);
			else
				world.erase(path);
			break;
		}
		case 3:
		{
			static const std::vector<std::string> ABSOLUTE = { "/abs/pic.png", "/abs/anim.gif", "/abs/plain", "/abs/a,b.png", "/abs/empty", "/abs/denied", "relative/file", "~/tilde" };
			const std::string path = pick(ABSOLUTE);
			switch (below(4))
			{
			case 0:
				world.file(path, randomBytes());
				break;
			case 1:
				world.folder(path);
				break;
			case 2:
				world.unreadable(path, "Permission denied");
				break;
			default:
				world.erase(path);
				break;
			}
			break;
		}
		default:
			world.themeSet = randomTheme();
			break;
		}
	}

	struct Side
	{
		World* world;
		std::vector<std::string> logs;
	};

	class OldHost : public OldResourceManager::Host
	{
	  public:
		explicit OldHost(Side& side)
		    : mSide(side) {}

		std::string themeSet() const override
		{
			return mSide.world->themeSet;
		}
		std::string userThemesPath() const override
		{
			return mSide.world->userThemes;
		}
		std::string themesPath() const override
		{
			return mSide.world->themes;
		}
		std::string dataPath() const override
		{
			return mSide.world->data;
		}
		std::string emulationStationPath() const override
		{
			return mSide.world->emulationStation;
		}
		std::string exePath() const override
		{
			return mSide.world->exe;
		}
		std::vector<std::string> systemDataPaths() const override
		{
			return mSide.world->systemData;
		}
		std::string cwdPath() const override
		{
			return mSide.world->cwd;
		}
		bool isDirectory(const std::string& path) const override
		{
			return mSide.world->isDirectory(path);
		}
		bool exists(const std::string& path) const override
		{
			return mSide.world->exists(path);
		}
		std::string canonicalPath(const std::string& path) const override
		{
			return mSide.world->canonicalPath(path);
		}

		bool readFile(const std::string& path, std::string& data, std::string& error) const override
		{
			return mSide.world->readFile(path, data, error);
		}

		void log(OldResourceManager::Level level, const std::string& line) const override
		{
			mSide.logs.push_back((level == OldResourceManager::Level::Error ? "E:" : "D:") + line);
		}

	  private:
		Side& mSide;
	};

	void give(const std::string& value, void* out, EsAppend append)
	{
		if (!value.empty())
			append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	void addText(const std::string& value, void* out, EsAppend add)
	{
		add(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	Side& sideOf(void* context)
	{
		return *static_cast<Side*>(context);
	}

	void ffiThemeSet(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->themeSet, out, append);
	}

	void ffiUserThemesPath(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->userThemes, out, append);
	}

	void ffiThemesPath(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->themes, out, append);
	}

	void ffiDataPath(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->data, out, append);
	}

	void ffiEmulationStationPath(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->emulationStation, out, append);
	}

	void ffiExePath(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->exe, out, append);
	}

	void ffiSystemDataPaths(void* context, void* out, EsAppend add)
	{
		for (const std::string& folder : sideOf(context).world->systemData)
			addText(folder, out, add);
	}

	void ffiCwdPath(void* context, void* out, EsAppend append)
	{
		give(sideOf(context).world->cwd, out, append);
	}

	bool ffiIsDirectory(void* context, EsText path)
	{
		return sideOf(context).world->isDirectory(text(path));
	}

	bool ffiExists(void* context, EsText path)
	{
		return sideOf(context).world->exists(text(path));
	}

	void ffiCanonicalPath(void* context, EsText path, void* out, EsAppend append)
	{
		give(sideOf(context).world->canonicalPath(text(path)), out, append);
	}

	bool ffiReadFile(void* context, EsText path, void* out, EsAppend append, void* error, EsAppend appendError)
	{
		std::string bytes;
		std::string reason;
		if (!sideOf(context).world->readFile(text(path), bytes, reason))
		{
			give(reason, error, appendError);
			return false;
		}
		give(bytes, out, append);
		return true;
	}

	void ffiLog(void* context, EsResourceLevel level, EsText message)
	{
		sideOf(context).logs.push_back((level == EsResourceLevel::Error ? "E:" : "D:") + text(message));
	}

	EsResourceHost makeHost(Side* side)
	{
		return { side,
			ffiThemeSet,
			ffiUserThemesPath,
			ffiThemesPath,
			ffiDataPath,
			ffiEmulationStationPath,
			ffiExePath,
			ffiSystemDataPaths,
			ffiCwdPath,
			ffiIsDirectory,
			ffiExists,
			ffiCanonicalPath,
			ffiReadFile,
			ffiLog };
	}

	void compareLogs(Side& oldSide, Side& newSide, const std::string& what)
	{
		if (oldSide.logs != newSide.logs)
		{
			if (++failures <= 12)
			{
				printf("FAILED %s logs\n", what.c_str());
				for (size_t i = 0; i < std::max(oldSide.logs.size(), newSide.logs.size()); ++i)
				{
					const std::string oldLine = i < oldSide.logs.size() ? oldSide.logs[i] : "(none)";
					const std::string newLine = i < newSide.logs.size() ? newSide.logs[i] : "(none)";
					if (oldLine != newLine)
						printf("  old: %s\n  new: %s\n", oldLine.c_str(), newLine.c_str());
				}
			}
		}
		oldSide.logs.clear();
		newSide.logs.clear();
	}

	void comparePaths(OldResourceManager::ResourceManager& old, EsResourceManager* now, OldHost& oldHost, const EsResourceHost& newHost, Side& oldSide, Side& newSide)
	{
		const std::vector<std::string> expected = old.getResourcePaths(oldHost);
		std::vector<std::string> actual;
		es_resource_manager_paths(now, &newHost, &actual, Utils::RustText::addItem);
		check(expected == actual, "getResourcePaths");
		compareLogs(oldSide, newSide, "getResourcePaths");
	}

	void compareResourcePath(OldResourceManager::ResourceManager& old, EsResourceManager* now, OldHost& oldHost, const EsResourceHost& newHost, Side& oldSide, Side& newSide, const std::string& path)
	{
		const std::string expected = old.getResourcePath(path, oldHost);
		std::string actual;
		es_resource_manager_path(now, &newHost, view(path), &actual, Utils::RustText::append);
		check(expected == actual, "getResourcePath(" + escaped(path) + ")");
		compareLogs(oldSide, newSide, "getResourcePath");
	}

	void compareFileExists(OldResourceManager::ResourceManager& old, EsResourceManager* now, OldHost& oldHost, const EsResourceHost& newHost, Side& oldSide, Side& newSide, const std::string& path)
	{
		const bool expected = old.fileExists(path, oldHost);
		const bool actual = es_resource_manager_file_exists(now, &newHost, view(path));
		check(expected == actual, "fileExists(" + escaped(path) + ")");
		compareLogs(oldSide, newSide, "fileExists");
	}

	void compareFileData(OldResourceManager::ResourceManager& old, EsResourceManager* now, OldHost& oldHost, const EsResourceHost& newHost, Side& oldSide, Side& newSide, const std::string& path)
	{
		const OldResourceManager::Data expected = old.getFileData(path, oldHost);
		std::string actual;
		const bool found = es_resource_manager_file_data(now, &newHost, view(path), &actual, Utils::RustText::append);
		check(found == expected.present && actual == expected.bytes, "getFileData(" + escaped(path) + ")");
		compareLogs(oldSide, newSide, "getFileData");
	}

	void oneCase()
	{
		World world;
		randomizePaths(world);
		world.themeSet = randomTheme();
		populateWorld(world);

		OldResourceManager::ResourceManager old;
		EsResourceManager* const now = es_resource_manager_new();
		Side oldSide = { &world };
		Side newSide = { &world };
		OldHost oldHost(oldSide);
		const EsResourceHost newHost = makeHost(&newSide);

		const std::vector<std::string> all = candidates(world);
		comparePaths(old, now, oldHost, newHost, oldSide, newSide);
		compareResourcePath(old, now, oldHost, newHost, oldSide, newSide, ":/");

		for (int step = 0, steps = 15 + below(30); step < steps; ++step)
		{
			switch (below(12))
			{
			case 0:
			case 1:
			case 2:
				world.themeSet = randomTheme();
				break;
			case 3:
			case 4:
				mutateWorld(world);
				break;
			case 5:
			case 6:
				comparePaths(old, now, oldHost, newHost, oldSide, newSide);
				break;
			case 7:
			case 8:
				compareResourcePath(old, now, oldHost, newHost, oldSide, newSide, pick(all));
				break;
			case 9:
				compareFileExists(old, now, oldHost, newHost, oldSide, newSide, pick(all));
				break;
			case 10:
				compareFileData(old, now, oldHost, newHost, oldSide, newSide, pick(all));
				break;
			default:
				compareFileExists(old, now, oldHost, newHost, oldSide, newSide, randomPath());
				break;
			}
		}

		comparePaths(old, now, oldHost, newHost, oldSide, newSide);
		for (int i = 0; i < 8; ++i)
		{
			const std::string path = i < 4 ? pick(all) : randomPath();
			switch (below(3))
			{
			case 0:
				compareResourcePath(old, now, oldHost, newHost, oldSide, newSide, path);
				break;
			case 1:
				compareFileExists(old, now, oldHost, newHost, oldSide, newSide, path);
				break;
			default:
				compareFileData(old, now, oldHost, newHost, oldSide, newSide, path);
				break;
			}
		}

		es_resource_manager_free(now);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 1500; ++i)
		oneCase();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
