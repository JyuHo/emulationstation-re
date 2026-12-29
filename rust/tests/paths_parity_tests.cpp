// Compares the paths computed in Rust with the C++ rules of Paths that it replaced (reference/OldPaths.h),
// on simulated Linux and Windows systems and disks. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_paths.h"
#include "reference/OldPaths.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace
{
	struct Node
	{
		bool isDir = false;
		std::string content;
		bool operator==(const Node&) const = default;
	};

	struct ScenarioHost
	{
		bool windows = false;
		std::string home;
		std::string cwd;
		std::optional<std::string> runtime;
		OldPaths::UserFolders folders;
		std::optional<OldPaths::UserFolders> chosenFolders;
		std::vector<std::string> configFolders;
		std::vector<std::string> dataFolders;
		std::vector<std::string> videoFilters;
		std::map<std::string, Node> nodes;
		std::map<std::string, unsigned> modes;
		std::vector<std::string> messages;
		std::set<std::string> failCopy;
		std::set<std::string> denyCreate;
		std::optional<bool> lastHomeChosen;

		std::string key(const std::string& path) const
		{
			std::string generic = OldPaths::generic(path, windows);
			if (generic.empty() && !path.empty())
				return "/";
			if (windows && generic.size() == 2 && std::isalpha(static_cast<unsigned char>(generic[0])) != 0 && generic[1] == ':')
				return generic + "/";
			if (windows && generic.size() >= 3 && std::isalpha(static_cast<unsigned char>(generic[0])) != 0 && generic[1] == ':' && generic[2] == '/')
				return generic;
			return generic;
		}

		std::vector<std::string> prefixes(const std::string& path) const
		{
			std::string current = key(path);
			std::vector<std::string> result;
			while (true)
			{
				result.push_back(current);
				if (current.empty() || current == "/")
					break;
				if (windows && ((current.size() == 2 && current[1] == ':') || (current.size() == 3 && current[1] == ':' && current[2] == '/')))
					break;
				const std::string parent = OldPaths::parent(current);
				if (parent.empty() && current[0] != '/')
					break;
				std::string next = key(parent);
				if (next == current || next.empty())
					break;
				current = next;
			}
			return result;
		}

		void addDir(const std::string& path)
		{
			for (const std::string& prefix : prefixes(path))
				nodes.try_emplace(prefix, Node{ true, "" });
		}

		void write(const std::string& path, const std::string& content)
		{
			const std::string parent = OldPaths::parent(path);
			if (!parent.empty())
				addDir(parent);
			nodes.insert_or_assign(key(path), Node{ false, content });
		}

		void remove(const std::string& path)
		{
			nodes.erase(key(path));
		}

		bool hasFile(const std::string& path, const std::string& content) const
		{
			const auto it = nodes.find(key(path));
			return it != nodes.cend() && !it->second.isDir && it->second.content == content;
		}

		bool exists(const std::string& path) const
		{
			return nodes.find(key(path)) != nodes.cend();
		}

		bool isDirectory(const std::string& path) const
		{
			const auto it = nodes.find(key(path));
			return it != nodes.cend() && it->second.isDir;
		}

		bool isRegularFile(const std::string& path) const
		{
			const auto it = nodes.find(key(path));
			return it != nodes.cend() && !it->second.isDir;
		}

		bool createDirectory(const std::string& path)
		{
			const std::string k = key(path);
			if (denyCreate.count(k) != 0)
				return false;
			const std::vector<std::string> list = prefixes(path);
			for (const std::string& prefix : list)
			{
				const auto it = nodes.find(prefix);
				if (it != nodes.cend() && !it->second.isDir)
					return false;
			}
			for (auto it = list.crbegin(); it != list.crend(); ++it)
				nodes.insert_or_assign(*it, Node{ true, "" });
			return true;
		}

		bool createFolderAll(const std::string& path)
		{
			return createDirectory(path);
		}

		std::vector<std::string> listFolder(const std::string& path) const
		{
			const std::string folder = key(path);
			if (folder.empty())
				return {};
			const std::string prefix = folder.back() == '/' ? folder : folder + "/";
			std::set<std::string> names;
			for (const auto& [entry, node] : nodes)
			{
				if (entry.compare(0, prefix.size(), prefix) != 0)
					continue;
				const std::string rest = entry.substr(prefix.size());
				if (rest.empty() || rest.find('/') != std::string::npos || rest[0] == '.')
					continue;
				names.insert(rest);
			}
			std::vector<std::string> result;
			for (const std::string& name : names)
				result.push_back(folder.back() == '/' ? folder + name : folder + "/" + name);
			return result;
		}

		bool copyFile(const std::string& from, const std::string& to)
		{
			const std::string fromKey = key(from);
			const std::string toKey = key(to);
			if (failCopy.count(fromKey) != 0 || failCopy.count(toKey) != 0)
				return false;
			const auto source = nodes.find(fromKey);
			if (source == nodes.cend())
				return true;
			if (source->second.isDir)
				return false;
			const auto destination = nodes.find(toKey);
			if (destination != nodes.cend() && destination->second.isDir)
				return false;
			const std::string parent = OldPaths::parent(toKey);
			if (!parent.empty() && !createDirectory(parent))
				return false;
			nodes.insert_or_assign(toKey, source->second);
			return true;
		}

		void setMode(const std::string& path, unsigned mode)
		{
			modes.insert_or_assign(key(path), mode);
		}

		std::vector<std::string> readLines(const std::string& path) const
		{
			const auto it = nodes.find(key(path));
			if (it == nodes.cend() || it->second.isDir)
				return {};
			const std::string& content = it->second.content;
			std::vector<std::string> lines;
			size_t start = 0;
			while (start < content.size())
			{
				const size_t end = content.find('\n', start);
				const size_t stop = end == std::string::npos ? content.size() : end;
				lines.push_back(content.substr(start, stop - start));
				start = end == std::string::npos ? stop : end + 1;
			}
			return lines;
		}

		std::string readText(const std::string& path) const
		{
			const auto it = nodes.find(key(path));
			if (it == nodes.cend() || it->second.isDir)
				return "";
			const std::string& content = it->second.content;
			if (content.size() >= 3 && content.compare(0, 3, "\xEF\xBB\xBF") == 0)
				return content.substr(3);
			return content;
		}

		bool entryExists(const std::string& path) const
		{
			return exists(path);
		}

		bool entryIsDirectory(const std::string& path) const
		{
			return isDirectory(path);
		}

		bool rename(const std::string& from, const std::string& to)
		{
			const std::string fromKey = key(from);
			const std::string toKey = key(to);
			if (nodes.find(fromKey) == nodes.cend() || nodes.find(toKey) != nodes.cend())
				return false;
			const std::string prefix = fromKey + "/";
			std::vector<std::pair<std::string, Node>> moved;
			for (const auto& [path, node] : nodes)
				if (path == fromKey || path.compare(0, prefix.size(), prefix) == 0)
					moved.emplace_back(path, node);
			for (const auto& [path, node] : moved)
				nodes.erase(path);
			for (const auto& [path, node] : moved)
			{
				const std::string target = path == fromKey ? toKey : toKey + path.substr(fromKey.size());
				nodes.insert_or_assign(target, node);
			}
			return true;
		}

		void stderr(const std::string& text)
		{
			messages.push_back(text);
		}

		std::string filesFolder(const std::string& folder) const
		{
			if (windows)
			{
				const std::string data = folder + "/runtime/data";
				if (isDirectory(data))
					return data;
			}
			return folder;
		}

		std::string runtimeFolder(const std::string& state) const
		{
			return runtime.has_value() ? *runtime : state + "/run";
		}

		OldPaths::UserFolders userFolders(const std::string&, bool isHomeChosen)
		{
			lastHomeChosen = isHomeChosen;
			if (isHomeChosen && chosenFolders.has_value())
				return *chosenFolders;
			return folders;
		}

		bool sameResult(const ScenarioHost& other) const
		{
			return nodes == other.nodes && modes == other.modes && messages == other.messages && lastHomeChosen == other.lastHomeChosen;
		}
	};

	OldPaths::Host makeOldHost(ScenarioHost& host)
	{
		OldPaths::Host callbacks;
		callbacks.home = [&host]
		{ return host.home; };
		callbacks.filesFolder = [&host](const std::string& folder)
		{ return host.filesFolder(folder); };
		callbacks.userFolders = [&host](const std::string& home, bool chosen)
		{ return host.userFolders(home, chosen); };
		callbacks.runtimeFolder = [&host](const std::string& state)
		{ return host.runtimeFolder(state); };
		callbacks.configFolders = [&host]
		{ return host.configFolders; };
		callbacks.dataFolders = [&host]
		{ return host.dataFolders; };
		callbacks.videoFilterFolders = [&host]
		{ return host.videoFilters; };
		callbacks.cwd = [&host]
		{ return host.cwd; };
		callbacks.windows = host.windows;
		callbacks.exists = [&host](const std::string& path)
		{ return host.exists(path); };
		callbacks.isDirectory = [&host](const std::string& path)
		{ return host.isDirectory(path); };
		callbacks.isRegularFile = [&host](const std::string& path)
		{ return host.isRegularFile(path); };
		callbacks.createDirectory = [&host](const std::string& path)
		{ return host.createDirectory(path); };
		callbacks.listFolder = [&host](const std::string& path)
		{ return host.listFolder(path); };
		callbacks.copyFile = [&host](const std::string& from, const std::string& to)
		{ return host.copyFile(from, to); };
		callbacks.setMode = [&host](const std::string& path, unsigned mode)
		{ host.setMode(path, mode); };
		callbacks.readLines = [&host](const std::string& path)
		{ return host.readLines(path); };
		callbacks.readText = [&host](const std::string& path)
		{ return host.readText(path); };
		callbacks.entryExists = [&host](const std::string& path)
		{ return host.entryExists(path); };
		callbacks.entryIsDirectory = [&host](const std::string& path)
		{ return host.entryIsDirectory(path); };
		callbacks.rename = [&host](const std::string& from, const std::string& to)
		{ return host.rename(from, to); };
		callbacks.createFolderAll = [&host](const std::string& path)
		{ return host.createFolderAll(path); };
		callbacks.writeStderr = [&host](const std::string& text)
		{ host.stderr(text); };
		return callbacks;
	}

	std::string fromText(EsText text)
	{
		return text.length == 0 ? std::string() : std::string(reinterpret_cast<const char*>(text.data), text.length);
	}

	EsText toText(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	void give(void* out, EsAppend add, const std::string& text)
	{
		add(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void appendString(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	void addString(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::vector<std::string>*>(out)->emplace_back(reinterpret_cast<const char*>(data), length);
	}

	void cbHome(void* context, void* out, EsAppend add)
	{
		give(out, add, static_cast<ScenarioHost*>(context)->home);
	}

	void cbFilesFolder(void* context, EsText folder, void* out, EsAppend add)
	{
		give(out, add, static_cast<ScenarioHost*>(context)->filesFolder(fromText(folder)));
	}

	void cbUserFolders(void* context, EsText home, bool chosen, void* out, EsAppend add)
	{
		const OldPaths::UserFolders folders = static_cast<ScenarioHost*>(context)->userFolders(fromText(home), chosen);
		give(out, add, folders.config);
		give(out, add, folders.data);
		give(out, add, folders.cache);
		give(out, add, folders.state);
		give(out, add, folders.media);
		give(out, add, folders.emulators);
		give(out, add, folders.cores);
		give(out, add, folders.games);
	}

	void cbRuntimeFolder(void* context, EsText state, void* out, EsAppend add)
	{
		give(out, add, static_cast<ScenarioHost*>(context)->runtimeFolder(fromText(state)));
	}

	void cbConfigFolders(void* context, void* out, EsAppend add)
	{
		for (const std::string& folder : static_cast<ScenarioHost*>(context)->configFolders)
			give(out, add, folder);
	}

	void cbDataFolders(void* context, void* out, EsAppend add)
	{
		for (const std::string& folder : static_cast<ScenarioHost*>(context)->dataFolders)
			give(out, add, folder);
	}

	void cbVideoFilters(void* context, void* out, EsAppend add)
	{
		for (const std::string& folder : static_cast<ScenarioHost*>(context)->videoFilters)
			give(out, add, folder);
	}

	void cbCwd(void* context, void* out, EsAppend add)
	{
		give(out, add, static_cast<ScenarioHost*>(context)->cwd);
	}

	bool cbExists(void* context, EsText path)
	{
		return static_cast<ScenarioHost*>(context)->exists(fromText(path));
	}

	bool cbIsDirectory(void* context, EsText path)
	{
		return static_cast<ScenarioHost*>(context)->isDirectory(fromText(path));
	}

	bool cbIsRegularFile(void* context, EsText path)
	{
		return static_cast<ScenarioHost*>(context)->isRegularFile(fromText(path));
	}

	bool cbCreateDirectory(void* context, EsText path)
	{
		return static_cast<ScenarioHost*>(context)->createDirectory(fromText(path));
	}

	void cbListFolder(void* context, EsText path, void* out, EsAppend add)
	{
		for (const std::string& entry : static_cast<ScenarioHost*>(context)->listFolder(fromText(path)))
			give(out, add, entry);
	}

	bool cbCopyFile(void* context, EsText from, EsText to)
	{
		return static_cast<ScenarioHost*>(context)->copyFile(fromText(from), fromText(to));
	}

	void cbSetMode(void* context, EsText path, uint32_t mode)
	{
		static_cast<ScenarioHost*>(context)->setMode(fromText(path), mode);
	}

	void cbReadLines(void* context, EsText path, void* out, EsAppend add)
	{
		for (const std::string& line : static_cast<ScenarioHost*>(context)->readLines(fromText(path)))
			give(out, add, line);
	}

	void cbReadText(void* context, EsText path, void* out, EsAppend add)
	{
		give(out, add, static_cast<ScenarioHost*>(context)->readText(fromText(path)));
	}

	bool cbEntryExists(void* context, EsText path)
	{
		return static_cast<ScenarioHost*>(context)->entryExists(fromText(path));
	}

	bool cbEntryIsDirectory(void* context, EsText path)
	{
		return static_cast<ScenarioHost*>(context)->entryIsDirectory(fromText(path));
	}

	bool cbRename(void* context, EsText from, EsText to)
	{
		return static_cast<ScenarioHost*>(context)->rename(fromText(from), fromText(to));
	}

	bool cbCreateFolderAll(void* context, EsText path)
	{
		return static_cast<ScenarioHost*>(context)->createFolderAll(fromText(path));
	}

	void cbStderr(void* context, EsText text)
	{
		static_cast<ScenarioHost*>(context)->stderr(fromText(text));
	}

	EsPathsHost makeCHost(ScenarioHost& host)
	{
		EsPathsHost callbacks{};
		callbacks.context = &host;
		callbacks.home = cbHome;
		callbacks.filesFolder = cbFilesFolder;
		callbacks.userFolders = cbUserFolders;
		callbacks.runtimeFolder = cbRuntimeFolder;
		callbacks.configFolders = cbConfigFolders;
		callbacks.dataFolders = cbDataFolders;
		callbacks.videoFilterFolders = cbVideoFilters;
		callbacks.cwd = cbCwd;
		callbacks.exists = cbExists;
		callbacks.isDirectory = cbIsDirectory;
		callbacks.isRegularFile = cbIsRegularFile;
		callbacks.createDirectory = cbCreateDirectory;
		callbacks.listFolder = cbListFolder;
		callbacks.copyFile = cbCopyFile;
		callbacks.setMode = cbSetMode;
		callbacks.readLines = cbReadLines;
		callbacks.readText = cbReadText;
		callbacks.entryExists = cbEntryExists;
		callbacks.entryIsDirectory = cbEntryIsDirectory;
		callbacks.rename = cbRename;
		callbacks.createFolderAll = cbCreateFolderAll;
		callbacks.writeStderr = cbStderr;
		callbacks.windowsPaths = host.windows;
		return callbacks;
	}

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for %s\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::string fieldText(const EsPaths* paths, EsPathsField field)
	{
		std::string value;
		es_paths_field(paths, static_cast<uint8_t>(field), &value, appendString);
		return value;
	}

	std::vector<std::string> listText(const EsPaths* paths, EsPathsList list)
	{
		std::vector<std::string> values;
		es_paths_list(paths, static_cast<uint8_t>(list), &values, addString);
		return values;
	}

	std::string oldField(const OldPaths::Paths& old, EsPathsField field)
	{
		switch (field)
		{
		case ES_PATHS_CONFIG:
			return old.mConfigPath;
		case ES_PATHS_DATA:
			return old.mDataPath;
		case ES_PATHS_CACHE:
			return old.mCachePath;
		case ES_PATHS_STATE:
			return old.mStatePath;
		case ES_PATHS_RUNTIME:
			return old.mRuntimePath;
		case ES_PATHS_MEDIA:
			return old.mMediaPath;
		case ES_PATHS_EMULATORS:
			return old.mEmulatorsPath;
		case ES_PATHS_CORES:
			return old.mCoresPath;
		case ES_PATHS_DEFAULT_ROMS:
			return old.mDefaultRomsPath;
		case ES_PATHS_CHOSEN_ROMS:
			return old.mChosenRomsPath;
		case ES_PATHS_ROOT:
			return old.mRootPath;
		case ES_PATHS_SYSTEM_CONF_FILE:
			return old.mSystemConfFilePath;
		case ES_PATHS_LOG:
			return old.mLogPath;
		case ES_PATHS_SCREENSHOTS:
			return old.mScreenShotsPath;
		case ES_PATHS_SAVES:
			return old.mSaveStatesPath;
		case ES_PATHS_MUSIC:
			return old.mMusicPath;
		case ES_PATHS_USER_MUSIC:
			return old.mUserMusicPath;
		case ES_PATHS_THEMES:
			return old.mThemesPath;
		case ES_PATHS_USER_THEMES:
			return old.mUserThemesPath;
		case ES_PATHS_KEYBOARD_MAPPINGS:
			return old.mKeyboardMappingsPath;
		case ES_PATHS_USER_KEYBOARD_MAPPINGS:
			return old.mUserKeyboardMappingsPath;
		case ES_PATHS_DECORATIONS:
			return old.mDecorationsPath;
		case ES_PATHS_USER_DECORATIONS:
			return old.mUserDecorationsPath;
		case ES_PATHS_SHADERS:
			return old.mShadersPath;
		case ES_PATHS_USER_SHADERS:
			return old.mUserShadersPath;
		case ES_PATHS_VIDEO_FILTERS:
			return old.mVideoFiltersPath;
		case ES_PATHS_USER_VIDEO_FILTERS:
			return old.mUserVideoFiltersPath;
		case ES_PATHS_EMULATIONSTATION:
			return old.mEmulationStationPath;
		case ES_PATHS_TIMEZONES:
			return old.mTimeZonesPath;
		case ES_PATHS_BIOS:
			return old.mBiosPath;
		case ES_PATHS_RETROACHIEVEMENT_SOUNDS:
			return old.mRetroachivementSounds;
		case ES_PATHS_USER_RETROACHIEVEMENT_SOUNDS:
			return old.mUserRetroachivementSounds;
		case ES_PATHS_USER_MANUAL:
			return old.mUserManualPath;
		case ES_PATHS_VERSION_INFO:
			return old.mVersionInfoPath;
		case ES_PATHS_KODI:
			return old.mKodiPath;
		case ES_PATHS_ROMS:
			return old.getRomsPath();
		}
		return "";
	}

	void compareState(const OldPaths::Paths& old, const EsPaths* paths, const std::string& what)
	{
		for (int number = ES_PATHS_CONFIG; number <= ES_PATHS_ROMS; ++number)
		{
			const EsPathsField field = static_cast<EsPathsField>(number);
			const std::string expected = oldField(old, field);
			const std::string actual = fieldText(paths, field);
			CHECK(expected == actual, what + " field " + std::to_string(number) + ": old=\"" + expected + "\" new=\"" + actual + "\"");
		}
		CHECK(old.mSystemConfigPaths == listText(paths, ES_PATHS_SYSTEM_CONFIG), what + " system config paths");
		CHECK(old.mSystemDataPaths == listText(paths, ES_PATHS_SYSTEM_DATA), what + " system data paths");
		CHECK(old.mAbsentFolders == listText(paths, ES_PATHS_ABSENT_FOLDERS), what + " absent folders");
	}

	struct Scenario
	{
		ScenarioHost host;
		std::optional<std::string> homeSet;
		std::optional<std::string> exeArg;
		bool getHomeBefore = true;
		bool reloadOverrides = false;
		std::optional<std::string> installFolder;
		std::optional<std::string> mutateChosen;
		std::optional<std::string> mutateBios;
		std::optional<std::string> mutateSaves;
		std::optional<std::string> mutateScreenshots;
		std::optional<std::vector<std::string>> mutateAbsent;
		std::vector<std::string> lookupNames;
	};

	EsPathsMirror makeMirror(const OldPaths::Paths& old, const std::vector<EsText>& absent)
	{
		EsPathsMirror mirror{};
		mirror.chosenRomsPath = toText(old.mChosenRomsPath);
		mirror.rootPath = toText(old.mRootPath);
		mirror.systemConfFilePath = toText(old.mSystemConfFilePath);
		mirror.logPath = toText(old.mLogPath);
		mirror.screenShotsPath = toText(old.mScreenShotsPath);
		mirror.saveStatesPath = toText(old.mSaveStatesPath);
		mirror.musicPath = toText(old.mMusicPath);
		mirror.userMusicPath = toText(old.mUserMusicPath);
		mirror.themesPath = toText(old.mThemesPath);
		mirror.userThemesPath = toText(old.mUserThemesPath);
		mirror.keyboardMappingsPath = toText(old.mKeyboardMappingsPath);
		mirror.userKeyboardMappingsPath = toText(old.mUserKeyboardMappingsPath);
		mirror.decorationsPath = toText(old.mDecorationsPath);
		mirror.userDecorationsPath = toText(old.mUserDecorationsPath);
		mirror.shadersPath = toText(old.mShadersPath);
		mirror.userShadersPath = toText(old.mUserShadersPath);
		mirror.videoFiltersPath = toText(old.mVideoFiltersPath);
		mirror.userVideoFiltersPath = toText(old.mUserVideoFiltersPath);
		mirror.retroachievementSounds = toText(old.mRetroachivementSounds);
		mirror.userRetroachievementSounds = toText(old.mUserRetroachivementSounds);
		mirror.emulationStationPath = toText(old.mEmulationStationPath);
		mirror.timeZonesPath = toText(old.mTimeZonesPath);
		mirror.kodiPath = toText(old.mKodiPath);
		mirror.biosPath = toText(old.mBiosPath);
		mirror.versionInfoPath = toText(old.mVersionInfoPath);
		mirror.userManualPath = toText(old.mUserManualPath);
		mirror.absentFolders = { absent.empty() ? nullptr : absent.data(), absent.size() };
		return mirror;
	}

	void runScenario(const Scenario& scenario, int index)
	{
		const std::string label = "scenario " + std::to_string(index);
		ScenarioHost oldHost = scenario.host;
		ScenarioHost newHost = scenario.host;
		OldPaths::Paths old;
		OldPaths::Host oldCallbacks = makeOldHost(oldHost);
		EsPathsHost newCallbacks = makeCHost(newHost);
		EsPaths* paths = es_paths_new();

		if (scenario.homeSet.has_value())
		{
			old.setHomePath(oldCallbacks, *scenario.homeSet);
			std::string stored;
			es_paths_set_home(paths, &newCallbacks, toText(*scenario.homeSet), &stored, appendString);
			CHECK(stored == old.homePath, label + " set home: old=\"" + old.homePath + "\" new=\"" + stored + "\"");
		}
		else if (scenario.getHomeBefore)
		{
			const std::string expected = old.getHomePath(oldCallbacks);
			std::string actual;
			es_paths_get_home(paths, &newCallbacks, &actual, appendString);
			CHECK(expected == actual, label + " get home: old=\"" + expected + "\" new=\"" + actual + "\"");
		}

		if (scenario.exeArg.has_value())
		{
			old.setExePath(oldCallbacks, *scenario.exeArg);
			std::string stored;
			es_paths_set_exe(paths, &newCallbacks, toText(*scenario.exeArg), &stored, appendString);
			CHECK(stored == old.exePath, label + " set exe: old=\"" + old.exePath + "\" new=\"" + stored + "\"");
		}
		{
			const std::string expected = old.getExePath();
			std::string actual;
			es_paths_get_exe(paths, &actual, appendString);
			CHECK(expected == actual, label + " get exe: old=\"" + expected + "\" new=\"" + actual + "\"");
		}
		{
			const std::string expected = old.getHomePath(oldCallbacks);
			std::string actual;
			es_paths_get_home(paths, &newCallbacks, &actual, appendString);
			CHECK(expected == actual, label + " home after set: old=\"" + expected + "\" new=\"" + actual + "\"");
		}

		old.initialize(oldCallbacks);
		es_paths_initialize(paths, &newCallbacks);
		compareState(old, paths, label + " initial");
		CHECK(oldHost.lastHomeChosen == newHost.lastHomeChosen, label + " home chosen flag");

		if (scenario.reloadOverrides)
		{
			old.loadCustomConfiguration(oldCallbacks, true);
			es_paths_load_custom_configuration(paths, &newCallbacks, true);
			compareState(old, paths, label + " reload overrides");
		}

		for (const std::string& name : scenario.lookupNames)
		{
			const std::string oldSystem = old.findSystemFile(oldCallbacks, name);
			std::string newSystem;
			es_paths_find_system_file(paths, &newCallbacks, toText(name), &newSystem, appendString);
			CHECK(oldSystem == newSystem, label + " findSystemFile(" + name + "): old=\"" + oldSystem + "\" new=\"" + newSystem + "\"");

			const std::string oldEs = old.findEmulationStationFile(oldCallbacks, name);
			std::string newEs;
			es_paths_find_emulationstation_file(paths, &newCallbacks, toText(name), &newEs, appendString);
			CHECK(oldEs == newEs, label + " findEmulationStationFile(" + name + "): old=\"" + oldEs + "\" new=\"" + newEs + "\"");
		}

		std::vector<std::string> absenceCandidates;
		for (int number = ES_PATHS_CONFIG; number <= ES_PATHS_ROMS; ++number)
		{
			const std::string value = oldField(old, static_cast<EsPathsField>(number));
			if (!value.empty())
				absenceCandidates.push_back(value);
		}
		absenceCandidates.push_back("");
		absenceCandidates.push_back("/mnt/custom");
		absenceCandidates.push_back("C:/mnt/custom");
		for (const std::string& candidate : absenceCandidates)
		{
			const bool oldAbsent = old.isAbsent(candidate);
			const bool newAbsent = es_paths_is_absent(paths, toText(candidate));
			CHECK(oldAbsent == newAbsent, label + " isAbsent(\"" + candidate + "\")");
		}

		if (scenario.mutateChosen.has_value())
			old.mChosenRomsPath = *scenario.mutateChosen;
		if (scenario.mutateBios.has_value())
			old.mBiosPath = *scenario.mutateBios;
		if (scenario.mutateSaves.has_value())
			old.mSaveStatesPath = *scenario.mutateSaves;
		if (scenario.mutateScreenshots.has_value())
			old.mScreenShotsPath = *scenario.mutateScreenshots;
		if (scenario.mutateAbsent.has_value())
			old.mAbsentFolders = *scenario.mutateAbsent;

		std::vector<EsText> absentTexts;
		for (const std::string& folder : old.mAbsentFolders)
			absentTexts.push_back(toText(folder));
		const EsPathsMirror mirror = makeMirror(old, absentTexts);
		es_paths_sync(paths, &mirror);
		compareState(old, paths, label + " after sync");
		CHECK(old.getRomsPath() == fieldText(paths, ES_PATHS_ROMS), label + " roms path after sync");
		for (const std::string& candidate : absenceCandidates)
		{
			const bool oldAbsent = old.isAbsent(candidate);
			const bool newAbsent = es_paths_is_absent(paths, toText(candidate));
			CHECK(oldAbsent == newAbsent, label + " isAbsent after sync(\"" + candidate + "\")");
		}
		for (const std::string& absent : old.mAbsentFolders)
			CHECK(es_paths_is_absent(paths, toText(absent)), label + " absent folder \"" + absent + "\" is known");

		const bool oldCreated = old.createUserDirectories(oldCallbacks);
		const bool newCreated = es_paths_create_user_directories(paths, &newCallbacks);
		CHECK(oldCreated == newCreated, label + " createUserDirectories return");
		compareState(old, paths, label + " after directories");
		CHECK(oldHost.sameResult(newHost), label + " side effects after directories");

		if (scenario.installFolder.has_value())
		{
			old.installDefaultGames(oldCallbacks, *scenario.installFolder);
			es_paths_install_default_games(paths, &newCallbacks, toText(*scenario.installFolder));
			CHECK(oldHost.sameResult(newHost), label + " side effects after installDefaultGames");
		}

		es_paths_free(paths);
	}

	struct Random
	{
		std::mt19937_64 generator{ 20261229 };

		bool coin(int percent)
		{
			return static_cast<int>(generator() % 100) < percent;
		}

		template <typename T>
		const T& pick(const std::vector<T>& values)
		{
			return values[static_cast<size_t>(generator() % values.size())];
		}

		int range(int low, int high)
		{
			return low + static_cast<int>(generator() % static_cast<size_t>(high - low + 1));
		}
	};

	std::string canonicalFor(ScenarioHost& host, const std::string& path)
	{
		OldPaths::Host callbacks = makeOldHost(host);
		return OldPaths::canonical(callbacks, path, host.windows);
	}

	void setLinuxLayout(Scenario& scenario, bool chosen)
	{
		ScenarioHost& host = scenario.host;
		host.windows = false;
		host.home = chosen ? "/mnt/home/me" : "/home/me";
		host.cwd = "/work";
		host.runtime = "/run/user/1000/emulationstation";
		const std::string home = host.home;
		host.folders.config = home + "/.config/emulationstation";
		host.folders.data = home + "/.local/share/emulationstation";
		host.folders.cache = home + "/.cache/emulationstation";
		host.folders.state = home + "/.local/state/emulationstation";
		host.folders.media = host.folders.data;
		host.folders.emulators = host.folders.data + "/emulators";
		host.folders.cores = host.folders.data + "/cores";
		host.folders.games = home + "/ROMs";
		host.configFolders = { "/etc/xdg/emulationstation" };
		host.dataFolders = { "/usr/local/share/emulationstation", "/usr/share/emulationstation" };
		host.videoFilters = { "/usr/lib/retroarch/filters/video", "/usr/lib/x86_64-linux-gnu/retroarch/filters/video", "/usr/lib/aarch64-linux-gnu/retroarch/filters/video" };
		if (chosen)
			scenario.homeSet = home;
	}

	void setWindowsPortableLayout(Scenario& scenario)
	{
		ScenarioHost& host = scenario.host;
		host.windows = true;
		host.home = "C:/ES";
		host.cwd = "C:/work";
		host.runtime.reset();
		host.folders.config = host.home + "/config";
		host.folders.data = host.home + "/library";
		host.folders.cache = host.home + "/config/cache";
		host.folders.state = host.home + "/config";
		host.folders.media = host.home + "/media";
		host.folders.emulators = host.home + "/emulators/standalone";
		host.folders.cores = host.home + "/emulators/cores";
		host.folders.games = host.home + "/library/roms";
		host.configFolders = { "C:/ProgramData/emulationstation" };
		host.dataFolders = { "C:/ES", "C:/ProgramData/emulationstation" };
		host.videoFilters = { "C:/RetroArch-Win64/filters/video" };
	}

	void setWindowsAppDataLayout(Scenario& scenario)
	{
		ScenarioHost& host = scenario.host;
		host.windows = true;
		host.home = "C:/Users/me";
		host.cwd = "C:/work";
		host.runtime.reset();
		host.folders.config = "C:/Users/me/AppData/Roaming/emulationstation";
		host.folders.data = "C:/Users/me/AppData/Local/emulationstation/data";
		host.folders.cache = "C:/Users/me/AppData/Local/emulationstation/cache";
		host.folders.state = "C:/Users/me/AppData/Local/emulationstation/state";
		host.folders.media = host.folders.data;
		host.folders.emulators = host.folders.data + "/emulators";
		host.folders.cores = host.folders.data + "/cores";
		host.folders.games = host.home + "/ROMs";
		host.configFolders = { "C:/ProgramData/emulationstation" };
		host.dataFolders = { "C:/Program Files/ES", "C:/Program Files/share/emulationstation" };
		host.videoFilters = { "C:/RetroArch-Win64/filters/video" };
	}

	void setWindowsHomeLayout(Scenario& scenario)
	{
		ScenarioHost& host = scenario.host;
		host.windows = true;
		host.home = "C:/home/me";
		host.cwd = "C:/work";
		host.runtime.reset();
		host.folders.config = host.home + "/emulationstation/config";
		host.folders.data = host.home + "/emulationstation/data";
		host.folders.cache = host.home + "/emulationstation/cache";
		host.folders.state = host.home + "/emulationstation/state";
		host.folders.media = host.folders.data;
		host.folders.emulators = host.folders.data + "/emulators";
		host.folders.cores = host.folders.data + "/cores";
		host.folders.games = host.home + "/ROMs";
		host.configFolders = { "C:/ProgramData/emulationstation" };
		host.dataFolders = { "C:/Program Files/ES", "C:/Program Files/share/emulationstation" };
		host.videoFilters = { "C:/RetroArch-Win64/filters/video" };
		scenario.homeSet = host.home;
	}

	std::string randomRomFoldersList(Random& random)
	{
		const std::vector<std::string> lines = {
			"# Standard folders",
			"",
			"nes",
			" snes ",
			"snes",
			"megadrive",
			"megacd",
			"segacd",
			"dreamcast",
			"../outside",
			"bad/name",
			"..",
			".",
			"psx\xFF",
			"  \t  ",
			"#comment",
		};
		std::string list;
		const int count = random.range(1, 10);
		for (int i = 0; i < count; ++i)
			list += random.pick(lines) + random.pick<std::string>({ "\n", "\n", "\n", "\r\n" });
		if (random.coin(20) && !list.empty() && list.back() == '\n')
			list.pop_back();
		if (random.coin(10))
			list = "\xEF\xBB\xBF" + list;
		return list;
	}

	std::string randomIni(Random& random, ScenarioHost& host, const std::string& relativeTo, const std::string& home, bool windows)
	{
		const std::vector<std::string> keys = {
			"root", "log", "screenshots", "saves", "bios", "music", "themes", "padtokey",
			"decorations", "shaders", "videofilters", "retroachievementsounds", "timezones",
			"system.music", "system.themes", "system.padtokey", "system.decorations",
			"system.shaders", "system.videofilters", "system.retroachievementsounds",
			"config", "manual", "versioninfo", "kodi", "unknown"
		};
		const std::string drive = windows ? "C:" : "";
		std::vector<std::string> dirs = {
			drive + "/mnt/a",
			drive + "/mnt/b",
			drive + "/mnt/c/d",
			relativeTo + "/local",
			relativeTo + "/local/../other",
			home + "/chosen",
			"relative-dir",
		};
		std::vector<std::string> values;
		for (const std::string& dir : dirs)
		{
			if (random.coin(55))
				host.addDir(canonicalFor(host, dir));
			values.push_back(dir);
		}
		values.push_back(drive + "/missing");
		values.push_back("./" + std::string("local"));
		values.push_back("./missing-relative");
		if (!home.empty())
		{
			values.push_back("~/chosen");
			values.push_back("~/missing");
		}
		values.push_back("plain-relative");
		values.push_back("a\\b\\" + std::string("c"));
		if (random.coin(25))
			host.addDir("plain-relative");

		std::string text;
		if (random.coin(8))
			text = "\xEF\xBB\xBF";
		const std::vector<std::string> noise = { "# comment=1", "; other=1", "noequal", "=emptykey", "empty=", "", "  ", "key = space" };
		const int count = random.range(0, 12);
		for (int i = 0; i < count; ++i)
		{
			std::string line;
			if (random.coin(25))
				line = random.pick(noise);
			else
			{
				line = random.pick(keys) + "=" + random.pick(values);
				if (random.coin(15))
					std::replace(line.begin(), line.end(), '/', '\\');
			}
			text += line + random.pick<std::string>({ "\n", "\n", "\n", "\r\n" });
		}
		return text;
	}

	Scenario randomScenario(Random& random)
	{
		Scenario scenario;
		const int layout = random.range(0, 5);
		switch (layout)
		{
		case 0:
			setLinuxLayout(scenario, false);
			break;
		case 1:
			setLinuxLayout(scenario, true);
			break;
		case 2:
			setWindowsPortableLayout(scenario);
			break;
		case 3:
			setWindowsAppDataLayout(scenario);
			break;
		case 4:
			setWindowsHomeLayout(scenario);
			break;
		default:
			setLinuxLayout(scenario, false);
			break;
		}

		ScenarioHost& host = scenario.host;
		if (layout == 5 || random.coin(6))
		{
			if (random.coin(45))
				host.folders.media.clear();
			if (random.coin(45))
				host.folders.emulators.clear();
			if (random.coin(45))
				host.folders.cores.clear();
			if (random.coin(45))
				host.folders.games.clear();
		}
		if (random.coin(5))
			host.home.clear();
		if (random.coin(20))
		{
			const std::vector<std::string> configs = {
				"/etc/xdg/emulationstation", "/usr/local/etc/emulationstation", "C:/ProgramData/emulationstation"
			};
			host.configFolders = { random.pick(configs) };
			if (random.coin(20))
				host.configFolders.push_back(host.configFolders.front());
			if (random.coin(10))
				host.configFolders.clear();
		}
		if (random.coin(20))
		{
			const std::vector<std::string> roots = {
				"/usr/local/share/emulationstation", "/usr/share/emulationstation", "/opt/es/share/emulationstation",
				"C:/Program Files/ES", "C:/Program Files/share/emulationstation", "C:/ES"
			};
			host.dataFolders = { random.pick(roots) };
			if (random.coin(55))
				host.dataFolders.push_back(random.pick(roots));
			if (random.coin(10))
				host.dataFolders.push_back(host.dataFolders.front());
			if (random.coin(8))
				host.dataFolders.clear();
		}
		if (random.coin(15))
			host.videoFilters.clear();
		if (random.coin(10) && !host.videoFilters.empty())
			host.videoFilters.insert(host.videoFilters.begin(), host.videoFilters.front());

		if (host.windows && host.home == "C:/ES" && random.coin(25))
		{
			host.home = "D:/EmulationStation";
			host.folders.config = host.home + "/config";
			host.folders.data = host.home + "/library";
			host.folders.cache = host.home + "/config/cache";
			host.folders.state = host.home + "/config";
			host.folders.media = host.home + "/media";
			host.folders.emulators = host.home + "/emulators/standalone";
			host.folders.cores = host.home + "/emulators/cores";
			host.folders.games = host.home + "/library/roms";
			host.dataFolders = { host.home, "C:/ProgramData/emulationstation" };
		}
		if (scenario.homeSet.has_value() && random.coin(20))
			scenario.homeSet = *scenario.homeSet + (random.coin(50) ? "/" : "\\");
		if (!scenario.homeSet.has_value() && random.coin(3))
			scenario.homeSet = host.home;

		// User directories and optional folders, sometimes there, sometimes blocked by a file.
		const std::vector<std::string> baseDirs = {
			host.folders.config, host.folders.data, host.folders.cache, host.folders.state,
			host.runtimeFolder(host.folders.state), host.folders.games
		};
		for (const std::string& dir : baseDirs)
			if (!dir.empty() && random.coin(35))
				host.addDir(dir);
		std::vector<std::string> optionalDirs = {
			host.folders.data + "/bios",
			host.folders.data + "/saves",
			host.folders.data + "/screenshots",
			host.folders.media + "/themes",
			host.folders.media + "/music",
			host.folders.media + "/shaders",
			host.folders.media + "/decorations",
			host.folders.media + "/videofilters",
			host.folders.config + "/padtokey",
			host.folders.media + "/sounds/retroachievements",
			host.folders.data + "/gamelists",
			host.folders.data + "/collections",
			host.folders.data + "/emulators",
			host.folders.data + "/cores",
			host.folders.config + "/emulators"
		};
		for (const std::string& dir : optionalDirs)
			if (!dir.empty() && random.coin(15))
				host.addDir(dir);
		if (random.coin(35) && !optionalDirs.empty())
			host.write(random.pick(optionalDirs), "blocked");
		if (random.coin(8) && !baseDirs.empty())
			host.write(random.pick(baseDirs), "blocked root");
		if (host.folders.games.size() > 0 && random.coin(10))
			host.write(host.folders.games, "blocked games");

		// System data roots and their contents.
		for (const std::string& root : host.dataFolders)
		{
			if (root.empty())
				continue;
			if (random.coin(75))
				host.addDir(root);
			for (const std::string& name : { "themes", "music", "decorations", "resources/decorations" })
				if (random.coin(25))
					host.addDir(root + "/" + name);
			if (random.coin(45))
				host.addDir(root + "/ports");
			if (random.coin(40))
				host.addDir(root + "/emulators");
			if (random.coin(35))
				host.addDir(root + "/resources/decorations");
			if (random.coin(25))
				host.write(root + "/es_systems.cfg", "<systemList/>");
			if (random.coin(15))
				host.write(root + "/about.info", "about");
			const std::vector<std::string> portFiles = { "start.sh", "other.xml", "launch.sh", "game.port", ".hidden", "sub" };
			for (const std::string& name : portFiles)
			{
				if (random.coin(30))
				{
					if (name == "sub")
						host.addDir(root + "/ports/" + name);
					else
						host.write(root + "/ports/" + name, "port " + name);
				}
			}
			if (random.coin(20))
				host.write(root + "/ports/nonutf8-\xFF.sh", "bytes");
			const std::vector<std::string> emulatorFiles = { "run.sh", "config.xml", "tool.sh" };
			for (const std::string& name : emulatorFiles)
				if (random.coin(30))
					host.write(root + "/emulators/" + name, "emulator " + name);
			if (random.coin(35))
				host.write(root + "/rom_folders.txt", randomRomFoldersList(random));
		}
		if (random.coin(20))
			for (const auto& [path, node] : host.nodes)
				if (path.find("/ports/") != std::string::npos)
				{
					host.failCopy.insert(path);
					break;
				}
		if (random.coin(10))
			host.write(host.folders.config + "/es_systems.cfg", "<systemList/>");

		// Video filter folders: some exist, one may be a file.
		for (const std::string& filter : host.videoFilters)
		{
			if (filter.empty())
				continue;
			if (random.coin(45))
				host.addDir(filter);
			else if (random.coin(10))
				host.write(filter, "not a folder");
		}

		// Executable argument: a file, a folder, missing, relative or the built-in resources.
		const std::string root = host.windows ? "C:/ES" : "/opt/es";
		const std::vector<std::string> exeCandidates = host.windows
		    ? std::vector<std::string>{ root + "/es.exe", "C:/Program Files/ES/emulationstation.exe", "D:/Games/ES/es.exe", ":/builtin", "bin/es.exe", root + "/" }
		    : std::vector<std::string>{ root + "/emulationstation", "/usr/bin/emulationstation", host.home + "/es/emulationstation", ":/builtin", "bin/emulationstation", "/opt/es/emulationstation/" };
		if (random.coin(88))
		{
			const std::string& candidate = random.pick(exeCandidates);
			scenario.exeArg = candidate;
			if (candidate.compare(0, 2, ":/") != 0 && random.coin(65))
				host.write(candidate, "binary");
			if (host.windows && candidate.compare(0, 2, ":/") != 0 && random.coin(35))
			{
				const std::string clean = OldPaths::generic(candidate, true);
				const std::string parent = OldPaths::parent(clean);
				if (!parent.empty())
					host.addDir(parent + "/runtime/data");
			}
		}

		// The installation folder of ES and the configuration file next to it or in the config folder.
		OldPaths::Paths probe;
		if (scenario.exeArg.has_value())
		{
			OldPaths::Host probeHost = makeOldHost(host);
			probe.setExePath(probeHost, *scenario.exeArg);
		}
		const std::string exeFolder = probe.exePath;
		if (!exeFolder.empty() && random.coin(25))
			host.addDir(exeFolder + "/resources/decorations");
		if (!exeFolder.empty() && random.coin(20))
			host.write(exeFolder + "/version.info", "version");
		if (!exeFolder.empty() && random.coin(25))
			host.addDir(exeFolder + "/scripts");
		if (!exeFolder.empty() && random.coin(25))
			host.write(exeFolder + "/es_systems.cfg", "<systemList/>");

		const std::string exeIni = exeFolder + "/emulationstation.ini";
		const std::string configIni = host.folders.config + "/emulationstation.ini";
		const int iniChoice = random.range(0, 9);
		const bool hasExeIni = iniChoice == 2 || iniChoice == 3 || iniChoice == 4 || iniChoice == 5 || iniChoice == 8;
		const bool hasConfigIni = iniChoice == 4 || iniChoice == 5 || iniChoice == 6 || iniChoice == 7 || iniChoice == 8 || (iniChoice == 9 && exeFolder.empty());
		std::string selectedIni;
		if (hasExeIni)
		{
			if (random.coin(10))
			{
				host.addDir(exeFolder);
			}
			const std::string relativeTo = OldPaths::parent(exeIni);
			host.write(exeIni, randomIni(random, host, relativeTo, host.home, host.windows));
			selectedIni = exeIni;
		}
		if (hasConfigIni)
		{
			host.addDir(host.folders.config);
			const std::string relativeTo = OldPaths::parent(configIni);
			host.write(configIni, randomIni(random, host, relativeTo, host.home, host.windows));
			if (selectedIni.empty())
				selectedIni = configIni;
		}

		if (!selectedIni.empty())
		{
			const std::string relativeTo = OldPaths::parent(selectedIni);
			std::vector<std::string> folderKeys = {
				"root", "log", "screenshots", "saves", "bios", "music", "themes", "padtokey",
				"decorations", "shaders", "videofilters", "retroachievementsounds", "timezones",
				"system.music", "system.themes", "system.padtokey", "system.decorations",
				"system.shaders", "system.videofilters", "system.retroachievementsounds"
			};
			for (const std::string& key : folderKeys)
			{
				if (!random.coin(22))
					continue;
				std::string first;
				std::string second;
				if (key.rfind("system.", 0) == 0)
				{
					const std::string name = OldPaths::generic(key.substr(7), host.windows);
					first = host.folders.config + "/" + name;
					second = relativeTo + "/../system/" + name;
				}
				else
				{
					first = relativeTo + "/../" + key;
					second = relativeTo + "/../system/" + key;
				}
				const std::string chosen = random.coin(50) ? first : second;
				host.addDir(canonicalFor(host, chosen));
			}
			for (const std::string& key : { "config", "kodi", "manual", "versioninfo" })
				if (random.coin(25))
					host.write(key, "file " + key);
		}

		// Chosen folders and absent folders, as ChosenFolders changes them in C++.
		const std::string custom = host.windows ? "C:/mnt/custom" : "/mnt/custom";
		if (random.coin(35))
		{
			const std::vector<std::string> chosenValues = { custom, host.folders.games, host.home + "/ROMs", "" };
			scenario.mutateChosen = random.pick(chosenValues);
			if (!scenario.mutateChosen->empty() && random.coin(50))
				host.addDir(*scenario.mutateChosen);
		}
		if (random.coin(20))
		{
			scenario.mutateBios = custom + "/bios";
			if (random.coin(50))
				host.addDir(*scenario.mutateBios);
		}
		if (random.coin(20))
		{
			scenario.mutateSaves = custom + "/saves";
			if (random.coin(50))
				host.addDir(*scenario.mutateSaves);
		}
		if (random.coin(20))
		{
			scenario.mutateScreenshots = custom + "/shots";
			if (random.coin(50))
				host.addDir(*scenario.mutateScreenshots);
		}
		if (random.coin(45))
		{
			std::vector<std::string> absent;
			const std::vector<std::string> candidates = {
				custom, host.folders.games, host.folders.data + "/bios", host.folders.data + "/saves",
				host.folders.data + "/screenshots", host.folders.data + "/gamelists"
			};
			for (const std::string& candidate : candidates)
				if (random.coin(30))
					absent.push_back(candidate);
			if (scenario.mutateChosen.has_value() && random.coin(50))
				absent.push_back(*scenario.mutateChosen);
			scenario.mutateAbsent = absent;
		}
		if (random.coin(25))
		{
			std::vector<std::string> values = { host.folders.games, custom, host.home + "/other-roms" };
			scenario.installFolder = random.pick(values);
		}
		scenario.reloadOverrides = random.coin(30);
		scenario.lookupNames = { "es_systems.cfg", "rom_folders.txt", "version.info", "about.info", "config", "manual", "missing", "", "sub/file", "nonutf8-\xFF.txt" };
		return scenario;
	}

	Scenario explicitLinuxFull()
	{
		Scenario scenario;
		setLinuxLayout(scenario, false);
		ScenarioHost& host = scenario.host;
		host.write("/opt/es/emulationstation", "binary");
		scenario.exeArg = "/opt/es/emulationstation";
		host.addDir("/usr/share/emulationstation/themes");
		host.addDir("/usr/local/share/emulationstation/music");
		host.addDir("/usr/share/emulationstation/decorations");
		host.addDir("/opt/es/resources/decorations");
		host.addDir("/usr/lib/retroarch/filters/video");
		host.write("/opt/es/emulationstation.ini", "bios=/mnt/bios\nsaves=./saves\n");
		host.addDir("/mnt/bios");
		host.addDir("/opt/es/saves");
		host.write("/usr/share/emulationstation/ports/start.sh", "port");
		host.write("/usr/share/emulationstation/ports/other.xml", "xml");
		host.write("/usr/share/emulationstation/emulators/run.sh", "run");
		host.write("/usr/share/emulationstation/rom_folders.txt", "nes\nmegacd\n");
		host.addDir("/home/me/ROMs/segacd");
		host.write("/usr/share/emulationstation/es_systems.cfg", "<systemList/>");
		host.write("/opt/es/version.info", "version");
		scenario.installFolder = "/mnt/other games";
		scenario.lookupNames = { "es_systems.cfg", "version.info", "rom_folders.txt", "about.info", "missing", "" };
		return scenario;
	}

	Scenario explicitLinuxBlockedAndErrors()
	{
		Scenario scenario;
		setLinuxLayout(scenario, false);
		ScenarioHost& host = scenario.host;
		host.write("/home/me/.cache/emulationstation", "blocked cache");
		host.write("/home/me/.local/state/emulationstation", "blocked state");
		host.write("/home/me/.local/share/emulationstation/bios", "blocked bios");
		host.write("/home/me/ROMs", "blocked roms");
		host.write("/usr/share/emulationstation/ports/start.sh", "port");
		host.write("/usr/share/emulationstation/ports/fail.xml", "xml");
		host.failCopy.insert(host.key("/usr/share/emulationstation/ports/fail.xml"));
		host.write("/usr/share/emulationstation/rom_folders.txt", "nes\nblocked\ndreamcast\n");
		host.addDir("/home/me/.local/share/emulationstation");
		host.write("/home/me/.local/share/emulationstation/dreamcast", "file blocks folder");
		scenario.lookupNames = { "es_systems.cfg", "missing" };
		return scenario;
	}

	Scenario explicitWindowsPortableWithDiscovery()
	{
		Scenario scenario;
		setWindowsPortableLayout(scenario);
		ScenarioHost& host = scenario.host;
		host.write("C:/ES/es.exe", "binary");
		host.addDir("C:/ES/runtime/data");
		scenario.exeArg = "C:/ES/es.exe";
		// These would be discovered by the non-portable discovery; the portable layout skips it.
		host.addDir("C:/themes");
		host.addDir("C:/system/shaders");
		host.addDir("C:/ES/config/decorations");
		host.addDir("C:/ES/media/decorations");
		host.write("C:/ES/emulationstation.ini", "themes=./missing\nshaders=./media/shaders\nbios=C:/ES/bios-custom\n");
		host.addDir("C:/ES/media/shaders");
		host.addDir("C:/ES/bios-custom");
		host.write("C:/ES/library/roms/segacd/a.cue", "old");
		host.write("C:/ProgramData/emulationstation/rom_folders.txt", "megacd\nnes\n");
		host.write("C:/ProgramData/emulationstation/ports/start.cmd", "start");
		host.write("C:/ProgramData/emulationstation/emulators/tool.exe", "exe");
		scenario.mutateChosen = "C:/ES/library/roms";
		scenario.mutateAbsent = std::vector<std::string>{ "C:/ES/library/bios" };
		scenario.lookupNames = { "rom_folders.txt", "version.info", "missing", "" };
		return scenario;
	}

	Scenario explicitWindowsAppDataDiscovery()
	{
		Scenario scenario;
		setWindowsAppDataLayout(scenario);
		ScenarioHost& host = scenario.host;
		host.write("C:/Program Files/ES/emulationstation.exe", "binary");
		scenario.exeArg = "C:/Program Files/ES/emulationstation.exe";
		host.addDir("C:/themes");
		host.addDir("C:/Users/me/AppData/Local/emulationstation/data/decorations");
		host.addDir("C:/Program Files/ES/resources/decorations");
		host.addDir("C:/Program Files/system/shaders");
		host.write("C:/Program Files/ES/emulationstation.ini", "bios=./bios\\custom\nsaves=C:/saves\\custom\nshaders=~/shaders\n");
		host.addDir("C:/Program Files/ES/bios/custom");
		host.addDir("C:/saves/custom");
		host.addDir("C:/Users/me/shaders");
		host.addDir("C:/Users/me/AppData/Roaming/emulationstation/shaders");
		host.write("C:/Program Files/ES/version.info", "version");
		scenario.lookupNames = { "version.info", "es_systems.cfg", "missing" };
		return scenario;
	}

	Scenario explicitHomeFallbackAndBuiltin()
	{
		Scenario scenario;
		setLinuxLayout(scenario, false);
		ScenarioHost& host = scenario.host;
		host.home.clear();
		host.cwd = "/work/cwd";
		scenario.homeSet = "";
		scenario.exeArg = ":/builtin/resources";
		host.write("config", "file");
		host.addDir("/work/cwd/themes");
		host.write("/work/cwd/emulationstation.ini", "root=./sub\nthemes=./themes\n");
		host.addDir("/work/cwd/sub");
		scenario.getHomeBefore = false;
		scenario.lookupNames = { "config", "missing" };
		return scenario;
	}

	Scenario explicitNonUtf8AndSegacd()
	{
		Scenario scenario;
		setLinuxLayout(scenario, false);
		ScenarioHost& host = scenario.host;
		host.home = "/home/\xFF";
		host.folders.config = "/home/\xFF/.config/emulationstation";
		host.folders.data = "/home/\xFF/.local/share/emulationstation";
		host.folders.cache = "/home/\xFF/.cache/emulationstation";
		host.folders.state = "/home/\xFF/.local/state/emulationstation";
		host.folders.media = host.folders.data;
		host.folders.emulators = host.folders.data + "/emulators";
		host.folders.cores = host.folders.data + "/cores";
		host.folders.games = "/home/\xFF/ROMs";
		host.write("/home/\xFF/es/emulationstation", "binary");
		scenario.exeArg = "/home/\xFF/es/emulationstation";
		host.write("/usr/share/emulationstation/rom_folders.txt", "megacd\nnes\n\xFF"
		                                                          "folder\n");
		host.addDir("/home/\xFF/ROMs/segacd");
		host.write("/home/\xFF/ROMs/segacd/a.cue", "cue");
		host.write("/usr/share/emulationstation/ports/\xFF.xml", "port");
		host.write("/opt/fichier-\xFF.txt", "x");
		scenario.lookupNames = { "rom_folders.txt", "fichier-\xFF.txt", "missing" };
		return scenario;
	}

	Scenario explicitChoiceOfIniAndFileDiscovery()
	{
		Scenario scenario;
		setLinuxLayout(scenario, false);
		ScenarioHost& host = scenario.host;
		host.write("/opt/es/emulationstation", "binary");
		scenario.exeArg = "/opt/es/emulationstation";
		host.addDir("/home/me/.config/emulationstation");
		host.write("/home/me/.config/emulationstation/emulationstation.ini", "bios=/mnt/config-bios\n");
		host.addDir("/mnt/config-bios");
		// The ini next to ES wins over the one in the config folder.
		host.write("/opt/es/emulationstation.ini", "bios=/mnt/exe-bios\n");
		host.addDir("/mnt/exe-bios");
		host.write("config", "file");
		host.write("manual", "file");
		host.write("versioninfo", "file");
		host.write("kodi", "file");
		host.addDir("/opt/decorations");
		host.addDir("/opt/system/themes");
		scenario.reloadOverrides = true;
		scenario.lookupNames = { "config", "manual", "missing" };
		return scenario;
	}

	Scenario explicitPortableBoundary()
	{
		Scenario scenario;
		setWindowsPortableLayout(scenario);
		ScenarioHost& host = scenario.host;
		host.write("C:/ES/es.exe", "binary");
		scenario.exeArg = "C:/ES/es.exe";
		host.folders.media = "C:/ES/other-media";
		host.folders.emulators.clear();
		host.folders.cores.clear();
		host.folders.games.clear();
		host.write("C:/ES/emulationstation.ini", "root=./missing\n");
		host.addDir("C:/system/decorations");
		host.addDir("C:/ES/system/music");
		scenario.lookupNames = { "rom_folders.txt", "missing" };
		return scenario;
	}

	Scenario explicitAbsentChosen()
	{
		Scenario scenario;
		setLinuxLayout(scenario, false);
		ScenarioHost& host = scenario.host;
		host.write("/usr/share/emulationstation/ports/start.sh", "port");
		host.write("/usr/share/emulationstation/rom_folders.txt", "nes\n");
		scenario.mutateChosen = "/mnt/absent-games";
		scenario.mutateAbsent = std::vector<std::string>{ "/mnt/absent-games", host.folders.data + "/bios" };
		scenario.installFolder = "/mnt/absent-games";
		return scenario;
	}
}   // namespace

int main()
{
	Random random;
	for (int i = 0; i < 1200; ++i)
		runScenario(randomScenario(random), i);

	std::vector<Scenario> explicitCases = {
		explicitLinuxFull(),
		explicitLinuxBlockedAndErrors(),
		explicitWindowsPortableWithDiscovery(),
		explicitWindowsAppDataDiscovery(),
		explicitHomeFallbackAndBuiltin(),
		explicitNonUtf8AndSegacd(),
		explicitChoiceOfIniAndFileDiscovery(),
		explicitPortableBoundary(),
		explicitAbsentChosen(),
	};
	for (size_t i = 0; i < explicitCases.size(); ++i)
		runScenario(explicitCases[i], 1200 + static_cast<int>(i));

	std::printf("all tests passed\n");
	return failures == 0 ? 0 : 1;
}
