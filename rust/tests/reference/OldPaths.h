#pragma once
#ifndef ES_REFERENCE_OLD_PATHS_H
#define ES_REFERENCE_OLD_PATHS_H

// The C++ rules of Paths.cpp, PathsConfig.cpp and PathsLookup.cpp that es-utils/src/paths.rs replaced,
// with the OS folders and the disk given by callbacks (see Host), so the parity test can simulate them.

#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace OldPaths
{
	struct UserFolders
	{
		std::string config;
		std::string data;
		std::string cache;
		std::string state;
		std::string media;
		std::string emulators;
		std::string cores;
		std::string games;
	};

	struct Host
	{
		std::function<std::string()> home;
		std::function<std::string(const std::string&)> filesFolder;
		std::function<UserFolders(const std::string&, bool)> userFolders;
		std::function<std::string(const std::string&)> runtimeFolder;
		std::function<std::vector<std::string>()> configFolders;
		std::function<std::vector<std::string>()> dataFolders;
		std::function<std::vector<std::string>()> videoFilterFolders;
		std::function<std::string()> cwd;
		bool windows = false;
		std::function<bool(const std::string&)> exists;
		std::function<bool(const std::string&)> isDirectory;
		std::function<bool(const std::string&)> isRegularFile;
		std::function<bool(const std::string&)> createDirectory;
		std::function<std::vector<std::string>(const std::string&)> listFolder;
		std::function<bool(const std::string&, const std::string&)> copyFile;
		std::function<void(const std::string&, unsigned)> setMode;
		std::function<std::vector<std::string>(const std::string&)> readLines;
		std::function<std::string(const std::string&)> readText;
		std::function<bool(const std::string&)> entryExists;
		std::function<bool(const std::string&)> entryIsDirectory;
		std::function<bool(const std::string&, const std::string&)> rename;
		std::function<bool(const std::string&)> createFolderAll;
		std::function<void(const std::string&)> stderr;
	};

	// The path helpers of origin/rust (Utils::FileSystem, already in Rust). A test can simulate Windows
	// paths on Linux too.
	inline bool isSeparator(char c)
	{
		return c == '/' || c == '\\';
	}

	inline bool hasDrive(const std::string& path, bool windows)
	{
		if (!windows || path.empty())
			return false;
		if (path.size() == 2)
			return std::isalpha(static_cast<unsigned char>(path[0])) != 0 && path[1] == ':';
		return path.size() >= 3 && std::isalpha(static_cast<unsigned char>(path[0])) != 0 && path[1] == ':' && path[2] == '/';
	}

	inline bool isDrive(const std::string& path, bool windows)
	{
		return path.size() == 2 && hasDrive(path, windows);
	}

	inline bool hasComputer(const std::string& path, bool windows)
	{
		return windows && path.size() >= 3 && isSeparator(path[0]) && isSeparator(path[1]) && !isSeparator(path[2]) && path[2] != '?' && path[2] != '.';
	}

	inline std::string generic(const std::string& path, bool windows)
	{
		const bool clean = path.find('\\') == std::string::npos && path.find("//") == std::string::npos && (path.empty() || path.back() != '/');
		if (clean)
			return path;

		std::string rest = path;
		if (rest.rfind("\\\\?\\", 0) == 0)
			rest.erase(0, 4);
		std::string out;
		if (hasComputer(rest, windows))
		{
			out = "//";
			rest.erase(0, 2);
		}
		for (char c : rest)
		{
			if (c == '\\')
				c = '/';
			if (c != '/' || out.empty() || out.back() != '/')
				out += c;
		}
		if (!out.empty() && out.back() == '/')
			out.pop_back();
		return out;
	}

	inline bool isBuiltin(const std::string& path)
	{
		return path.compare(0, 2, ":/") == 0;
	}

	inline bool isAbsolute(const std::string& path, bool windows)
	{
		const std::string clean = generic(path, windows);
		return isBuiltin(path) || (!clean.empty() && clean[0] == '/') || hasDrive(clean, windows);
	}

	inline size_t nameStart(const std::string& path)
	{
		for (size_t i = path.size(); i > 0; --i)
			if (isSeparator(path[i - 1]))
				return i;
		return 0;
	}

	inline std::string normalize(const std::string& path, bool windows)
	{
		if (path.find("/.") == std::string::npos)
			return path;

		const size_t last = nameStart(path);
		std::string out;
		size_t at = 0;
		while (at < last)
		{
			size_t slash = path.find('/', at);
			const size_t end = (slash == std::string::npos || slash >= last) ? last : slash + 1;
			const std::string folder = path.substr(at, end - at);
			at = end;
			if (folder == "./" && !out.empty())
				continue;
			if (folder == "../" && !out.empty())
			{
				const std::string trimmed = out.substr(0, out.size() - 1);
				const size_t parent = nameStart(trimmed);
				const std::string tail = out.substr(parent);
				if (tail == "/")
					continue;
				if (hasDrive(tail, windows))
					continue;
				if (tail == "./" || tail == "../")
					out += folder;
				else
					out.resize(parent);
				continue;
			}
			out += folder;
		}
		out += path.substr(last);
		return out;
	}

	inline std::string parent(const std::string& path)
	{
		for (size_t i = path.size(); i > 0; --i)
		{
			if (isSeparator(path[i - 1]))
				return i > 1 ? path.substr(0, i - 1) : "";
		}
		return "";
	}

	inline std::string fileName(const std::string& path)
	{
		for (size_t i = path.size(); i > 0; --i)
		{
			if (isSeparator(path[i - 1]))
				return i > 1 ? path.substr(i) : path;
		}
		return path;
	}

	inline std::vector<std::string> names(const std::string& path)
	{
		std::vector<std::string> out;
		size_t at = 0;
		while (at <= path.size())
		{
			const size_t slash = path.find('/', at);
			const size_t end = slash == std::string::npos ? path.size() : slash;
			if (end > at)
				out.push_back(path.substr(at, end - at));
			if (slash == std::string::npos)
				break;
			at = slash + 1;
		}
		return out;
	}

	inline void pushName(std::string& out, const std::string& name)
	{
		if (!out.empty() && out.back() != '/')
			out += '/';
		out += name;
	}

	inline std::string combine(const std::string& folderPath, const std::string& name, bool windows)
	{
		const std::string folder = generic(folderPath, windows);
		if (name.compare(0, 3, "/..") == 0)
		{
			const std::string target = generic(name, windows);
			const std::vector<std::string> targetNames = names(target);
			size_t up = 0;
			while (up < targetNames.size() && targetNames[up] == "..")
				++up;
			if (up > 0)
			{
				const std::vector<std::string> folderNames = names(folder);
				size_t count = folderNames.size() > up ? folderNames.size() - up : 0;
				if (hasDrive(folder, windows) && count < 1)
					count = 1;
				std::string out;
				if (!folder.empty() && folder[0] == '/')
					out += '/';
				if (hasComputer(folder, windows))
					out += '/';
				for (size_t i = 0; i < count; ++i)
					pushName(out, folderNames[i]);
				for (size_t i = up; i < targetNames.size(); ++i)
					pushName(out, targetNames[i]);
				return out;
			}
		}

		std::string out = folder;
		const bool joined = !name.empty() && isSeparator(name[0]);
		if ((!folder.empty() && folder.back() == ':' && !isDrive(folder, windows)) || !(folder.empty() || joined))
			out += '/';
		out += name;
		return out;
	}

	inline std::pair<std::string, bool> resolve(const std::string& path, const std::string& folder, const std::string& home, bool windows)
	{
		if (path == ".")
			return { generic(folder, windows), false };

		if (path.size() >= 2 && path[0] == '.' && isSeparator(path[1]))
		{
			const std::string joined = folder + path.substr(1);
			const std::string rest = path.substr(2);
			if (rest.size() >= 2 && rest[0] == '.' && (rest[1] == '.' || rest[1] == '/' || rest[1] == '\\'))
				return { joined, true };
			return { generic(joined, windows), false };
		}
		if (path.size() >= 2 && path[0] == '~' && isSeparator(path[1]) && !home.empty())
			return { home + path.substr(1), true };
		return { generic(path, windows), false };
	}

	inline std::string canonical(const Host& host, const std::string& path, bool windows);

	inline std::string resolveRelative(const Host& host, const std::string& path, const std::string& relativeTo, const std::string& home)
	{
		auto [out, unfinished] = resolve(path, relativeTo, home, host.windows);
		return unfinished ? canonical(host, out, host.windows) : out;
	}

	inline std::string canonical(const Host& host, const std::string& path, bool windows)
	{
		if (isBuiltin(path))
			return path;

		std::string value;
		if (isAbsolute(path, windows))
			value = generic(path, windows);
		else if (host.exists(path))
		{
			const std::string joined = host.cwd() + "/" + path;
			if (isAbsolute(joined, windows))
				value = normalize(generic(joined, windows), windows);
			else
				value = canonical(host, joined, windows);
		}
		else
			value = generic(path, windows);
		return normalize(value, windows);
	}

	inline bool startsWith(const std::string& text, const char* start)
	{
		const std::string prefix = start;
		return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
	}

	inline std::string replaceBackslashes(const std::string& text)
	{
		std::string out = text;
		for (char& c : out)
			if (c == '\\')
				c = '/';
		return out;
	}

	inline std::string firstExistingDirectory(const Host& host, const std::vector<std::string>& roots, const std::string& name)
	{
		for (const std::string& root : roots)
		{
			const std::string path = root + "/" + name;
			if (host.isDirectory(path))
				return path;
		}
		return "";
	}

	inline std::string trimLine(const std::string& raw)
	{
		size_t start = 0;
		size_t end = raw.size();
		auto blank = [](unsigned char c)
		{
			return c == ' ' || c == '\t' || c == '\n' || c == '\x0C' || c == '\r';
		};
		while (start < end && blank(static_cast<unsigned char>(raw[start])))
			++start;
		while (end > start && blank(static_cast<unsigned char>(raw[end - 1])))
			--end;
		return raw.substr(start, end - start);
	}

	inline std::vector<std::string> parseRomFolders(const std::string& text)
	{
		std::vector<std::string> folders;
		std::set<std::string> seen;
		size_t at = 0;
		while (at <= text.size())
		{
			const size_t end = text.find('\n', at);
			const std::string line = trimLine(text.substr(at, end == std::string::npos ? std::string::npos : end - at));
			at = end == std::string::npos ? text.size() + 1 : end + 1;
			if (line.empty() || line[0] == '#')
				continue;
			if (line.find('/') != std::string::npos || line.find('\\') != std::string::npos || line == "." || line == "..")
				continue;
			if (seen.insert(line).second)
				folders.push_back(line);
		}
		return folders;
	}

	class Paths
	{
	  public:
		std::string homePath;
		std::string exePath;
		bool homePathOverridden = false;

		std::string mConfigPath;
		std::string mDataPath;
		std::string mCachePath;
		std::string mStatePath;
		std::string mRuntimePath;
		std::string mMediaPath;
		std::string mEmulatorsPath;
		std::string mCoresPath;
		std::string mDefaultRomsPath;
		std::vector<std::string> mSystemConfigPaths;
		std::vector<std::string> mSystemDataPaths;
		std::string mChosenRomsPath;
		std::vector<std::string> mAbsentFolders;
		std::string mRootPath;
		std::string mSystemConfFilePath;
		std::string mLogPath;
		std::string mScreenShotsPath;
		std::string mSaveStatesPath;
		std::string mMusicPath;
		std::string mUserMusicPath;
		std::string mThemesPath;
		std::string mUserThemesPath;
		std::string mKeyboardMappingsPath;
		std::string mUserKeyboardMappingsPath;
		std::string mDecorationsPath;
		std::string mUserDecorationsPath;
		std::string mShadersPath;
		std::string mUserShadersPath;
		std::string mVideoFiltersPath;
		std::string mUserVideoFiltersPath;
		std::string mEmulationStationPath;
		std::string mTimeZonesPath;
		std::string mBiosPath;
		std::string mRetroachivementSounds;
		std::string mUserRetroachivementSounds;
		std::string mUserManualPath;
		std::string mVersionInfoPath;
		std::string mKodiPath;

		std::string getHomePath(const Host& host)
		{
			if (!homePath.empty())
				return homePath;
			homePath = generic(host.home(), host.windows);
			if (homePath.empty())
				homePath = host.cwd();
			homePath = generic(homePath, host.windows);
			return homePath;
		}

		void setHomePath(const Host& host, const std::string& path)
		{
			homePathOverridden = true;
			homePath = generic(path, host.windows);
		}

		std::string getExePath() const
		{
			return exePath;
		}

		void setExePath(const Host& host, const std::string& path)
		{
			std::string folder = canonical(host, path, host.windows);
			if (host.isRegularFile(folder))
				folder = parent(folder);
			exePath = host.filesFolder(generic(folder, host.windows));
		}

		void initialize(const Host& host)
		{
			const std::string home = getHomePath(host);
			const UserFolders user = host.userFolders(home, homePathOverridden);
			mConfigPath = user.config;
			mDataPath = user.data;
			mCachePath = user.cache;
			mStatePath = user.state;
			mRuntimePath = host.runtimeFolder(user.state);
			mMediaPath = user.media.empty() ? user.data : user.media;
			mEmulatorsPath = user.emulators.empty() ? user.data + "/emulators" : user.emulators;
			mCoresPath = user.cores.empty() ? user.data + "/cores" : user.cores;
			mDefaultRomsPath = user.games.empty() ? home + "/ROMs" : user.games;

			mSystemConfigPaths = host.configFolders();
			mSystemDataPaths = host.dataFolders();

			mEmulationStationPath = getExePath();
			mRootPath = home;

			mLogPath = mStatePath;
			mUserThemesPath = mMediaPath + "/themes";
			mThemesPath = firstExistingDirectory(host, mSystemDataPaths, "themes");
			mUserMusicPath = mMediaPath + "/music";
			mMusicPath = firstExistingDirectory(host, mSystemDataPaths, "music");
			mKeyboardMappingsPath = mConfigPath + "/padtokey";
			mUserKeyboardMappingsPath = mConfigPath + "/padtokey";
			mBiosPath = mDataPath + "/bios";
			mScreenShotsPath = mDataPath + "/screenshots";
			mSaveStatesPath = mDataPath + "/saves";
			mUserRetroachivementSounds = mMediaPath + "/sounds/retroachievements";
			mUserManualPath = mMediaPath + "/notice.pdf";
			mUserShadersPath = mMediaPath + "/shaders";
			mUserDecorationsPath = mMediaPath + "/decorations";
			mDecorationsPath = firstExistingDirectory(host, mSystemDataPaths, "decorations");
			if (mDecorationsPath.empty())
				mDecorationsPath = firstExistingDirectory(host, mSystemDataPaths, "resources/decorations");
			if (mDecorationsPath.empty())
			{
				const std::string localDecorations = mEmulationStationPath + "/resources/decorations";
				if (host.isDirectory(localDecorations))
					mDecorationsPath = localDecorations;
			}

			mUserVideoFiltersPath = mMediaPath + "/videofilters";
			for (const std::string& dir : host.videoFilterFolders())
			{
				if (host.isDirectory(dir))
				{
					mVideoFiltersPath = dir;
					break;
				}
			}

			const bool isPortableLayout = mDataPath == home + "/library" && mMediaPath == home + "/media";
			if (!isPortableLayout)
				loadCustomConfiguration(host, false);
			loadCustomConfiguration(host, true);
		}

		void loadCustomConfiguration(const Host& host, bool overridesOnly)
		{
			std::map<std::string, std::string*> files = {
				{ "config", &mSystemConfFilePath },
				{ "manual", &mUserManualPath },
				{ "versioninfo", &mVersionInfoPath },
				{ "kodi", &mKodiPath }
			};

			std::map<std::string, std::string*> folders = {
				{ "root", &mRootPath },
				{ "log", &mLogPath },
				{ "screenshots", &mScreenShotsPath },
				{ "saves", &mSaveStatesPath },
				{ "bios", &mBiosPath },
				{ "system.music", &mMusicPath },
				{ "music", &mUserMusicPath },
				{ "system.themes", &mThemesPath },
				{ "themes", &mUserThemesPath },
				{ "system.padtokey", &mKeyboardMappingsPath },
				{ "padtokey", &mUserKeyboardMappingsPath },
				{ "system.decorations", &mDecorationsPath },
				{ "decorations", &mUserDecorationsPath },
				{ "system.shaders", &mShadersPath },
				{ "shaders", &mUserShadersPath },
				{ "system.videofilters", &mVideoFiltersPath },
				{ "videofilters", &mUserVideoFiltersPath },
				{ "system.retroachievementsounds", &mRetroachivementSounds },
				{ "retroachievementsounds", &mUserRetroachivementSounds },
				{ "timezones", &mTimeZonesPath },
			};

			std::map<std::string, std::string> ret;

			std::string path = mEmulationStationPath + "/emulationstation.ini";
			if (!host.exists(path))
				path = mConfigPath + "/emulationstation.ini";
			if (!host.exists(path))
				return;

			const std::string relativeTo = parent(path);
			const std::string home = getHomePath(host);
			if (!overridesOnly)
			{
				for (auto var : folders)
				{
					std::string variable = var.first;
					if (variable == "root")
					{
						ret[variable] = parent(relativeTo);
						continue;
					}
					if (variable == "log")
					{
						ret[variable] = mStatePath;
						continue;
					}
					if (startsWith(variable, "system."))
					{
						auto name = generic(variable.substr(7), host.windows);
						auto dir = canonical(host, mConfigPath + "/" + name, host.windows);
						if (host.isDirectory(dir))
							ret[variable] = dir;
						else
						{
							auto dir = canonical(host, relativeTo + "/../system/" + name, host.windows);
							if (host.isDirectory(dir))
								ret[variable] = dir;
						}
					}
					else
					{
						auto dir = canonical(host, relativeTo + "/../" + variable, host.windows);
						if (host.isDirectory(dir))
							ret[variable] = dir;
						else
						{
							auto dir = canonical(host, relativeTo + "/../system/" + variable, host.windows);
							if (host.isDirectory(dir))
								ret[variable] = dir;
						}
					}
				}

				for (auto var : files)
				{
					auto file = resolveRelative(host, var.first, relativeTo, home);
					if (host.exists(file) && !host.isDirectory(file))
						ret[var.first] = file;
				}
			}
			else
			{
				for (const std::string& line : host.readLines(path))
				{
					const size_t idx = line.find('=');
					if (idx == std::string::npos || line.find('#') == 0 || line.find(';') == 0)
						continue;
					const std::string key = line.substr(0, idx);
					const std::string value = replaceBackslashes(line.substr(idx + 1));
					if (!key.empty() && !value.empty())
					{
						auto dir = resolveRelative(host, value, relativeTo, home);
						if (host.isDirectory(dir))
							ret[key] = dir;
					}
				}
			}

			for (auto vv : folders)
			{
				auto it = ret.find(vv.first);
				if (it == ret.cend())
					continue;
				(*vv.second) = it->second;
			}
			for (auto vv : files)
			{
				auto it = ret.find(vv.first);
				if (it == ret.cend())
					continue;
				(*vv.second) = it->second;
			}
		}

		std::string getRomsPath() const
		{
			return mChosenRomsPath.empty() ? mDefaultRomsPath : mChosenRomsPath;
		}

		bool isAbsent(const std::string& path) const
		{
			return std::find(mAbsentFolders.cbegin(), mAbsentFolders.cend(), path) != mAbsentFolders.cend();
		}

		std::string findSystemFile(const Host& host, const std::string& fileName) const
		{
			std::vector<std::string> roots = { mConfigPath, mEmulationStationPath };
			roots.insert(roots.end(), mSystemConfigPaths.cbegin(), mSystemConfigPaths.cend());
			roots.insert(roots.end(), mSystemDataPaths.cbegin(), mSystemDataPaths.cend());
			for (const std::string& root : roots)
			{
				if (root.empty())
					continue;
				const std::string path = root + "/" + fileName;
				if (host.exists(path))
					return path;
			}
			return "";
		}

		std::string findEmulationStationFile(const Host& host, const std::string& fileName) const
		{
			std::vector<std::string> roots = { mEmulationStationPath };
			roots.insert(roots.end(), mSystemDataPaths.cbegin(), mSystemDataPaths.cend());
			roots.push_back(mConfigPath);
			for (const std::string& root : roots)
			{
				if (root.empty())
					continue;
				const std::string path = root + "/" + fileName;
				if (host.exists(path))
					return path;
			}
			return "";
		}

		bool createUserDirectories(const Host& host)
		{
			bool ok = true;
			for (const std::string& dir : { mConfigPath, mDataPath, mCachePath, mStatePath, mRuntimePath })
			{
				if (host.isDirectory(dir))
					continue;
				host.createDirectory(dir);
				if (!host.isDirectory(dir))
				{
					host.stderr("Could not create directory \"" + dir + "\"\n");
					ok = false;
				}
			}

			const std::vector<std::string> optional = {
				mBiosPath,
				mSaveStatesPath,
				mScreenShotsPath,
				mUserThemesPath,
				mUserMusicPath,
				mUserShadersPath,
				mUserDecorationsPath,
				mUserVideoFiltersPath,
				mUserKeyboardMappingsPath,
				mUserRetroachivementSounds,
				mDataPath + "/gamelists",
				mDataPath + "/collections",
				mEmulatorsPath,
				mCoresPath,
				mConfigPath + "/emulators",
				getRomsPath(),
			};

			for (const std::string& dir : optional)
			{
				if (dir.empty() || isAbsent(dir) || host.isDirectory(dir))
					continue;
				host.createDirectory(dir);
				if (!host.isDirectory(dir))
					host.stderr("Could not create directory \"" + dir + "\"\n");
			}

			if (!isAbsent(getRomsPath()))
				installDefaultGames(host, getRomsPath());

			host.setMode(mRuntimePath, 0700);
			return ok;
		}

		void installDefaultGames(const Host& host, const std::string& romsFolder)
		{
			installDefaultRoms(host, romsFolder, "ports", "port");
			installDefaultRoms(host, romsFolder, "emulators", "emulator shortcut");
			installRomFolders(host, romsFolder);
		}

		void installDefaultRoms(const Host& host, const std::string& romsFolder, const std::string& folder, const std::string& kind) const
		{
			const std::string destinationRoot = combine(romsFolder, folder, host.windows);
			if (host.isDirectory(destinationRoot))
				return;
			host.createDirectory(destinationRoot);
			if (!host.isDirectory(destinationRoot))
				return;

			std::set<std::string> copied;
			for (const std::string& root : mSystemDataPaths)
			{
				const std::string defaults = combine(root, folder, host.windows);
				if (!host.isDirectory(defaults))
					continue;

				for (const std::string& file : host.listFolder(defaults))
				{
					if (host.isDirectory(file))
						continue;
					const std::string name = fileName(file);
					if (!copied.insert(name).second)
						continue;
					const std::string destination = combine(destinationRoot, name, host.windows);
					if (host.exists(destination))
						continue;
					if (!host.copyFile(file, destination))
					{
						host.stderr("Could not install " + kind + " \"" + destination + "\"\n");
						continue;
					}
					host.setMode(destination, name.size() >= 4 && name.compare(name.size() - 4, 4, ".xml") == 0 ? 0644 : 0755);
				}
			}
		}

		void installRomFolders(const Host& host, const std::string& romsFolder) const
		{
			const std::string list = findSystemFile(host, "rom_folders.txt");
			if (list.empty() || romsFolder.empty())
				return;

			const std::string content = host.readText(list);
			const std::vector<std::string> folders = parseRomFolders(content);
			if (std::find(folders.cbegin(), folders.cend(), "megacd") != folders.cend())
			{
				const std::string old = combine(romsFolder, "segacd", host.windows);
				const std::string now = combine(romsFolder, "megacd", host.windows);
				if (host.entryIsDirectory(old) && !host.entryExists(now))
					host.rename(old, now);
			}

			for (const std::string& name : folders)
			{
				const std::string path = combine(romsFolder, name, host.windows);
				if (!host.createFolderAll(path))
					host.stderr("Could not create system folder \"" + path + "\"\n");
			}
		}
	};
}   // namespace OldPaths

#endif   // ES_REFERENCE_OLD_PATHS_H
