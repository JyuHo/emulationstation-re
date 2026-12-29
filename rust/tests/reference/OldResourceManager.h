#pragma once
#ifndef ES_TESTS_REFERENCE_OLD_RESOURCE_MANAGER_H
#define ES_TESTS_REFERENCE_OLD_RESOURCE_MANAGER_H

// What ResourceManager did before its rules were written in Rust, for the parity test.

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

namespace OldResourceManager
{
	enum class Level
	{
		Error,
		Debug
	};

	// What ResourceManager asks to Paths, Settings and the disk.
	struct Host
	{
		virtual ~Host() = default;
		virtual std::string themeSet() const = 0;
		virtual std::string userThemesPath() const = 0;
		virtual std::string themesPath() const = 0;
		virtual std::string dataPath() const = 0;
		virtual std::string emulationStationPath() const = 0;
		virtual std::string exePath() const = 0;
		virtual std::vector<std::string> systemDataPaths() const = 0;
		virtual std::string cwdPath() const = 0;
		virtual bool isDirectory(const std::string& path) const = 0;
		virtual bool exists(const std::string& path) const = 0;
		virtual std::string canonicalPath(const std::string& path) const = 0;
		virtual bool readFile(const std::string& path, std::string& data, std::string& error) const = 0;
		virtual void log(Level level, const std::string& text) const = 0;
	};

	struct Data
	{
		bool present = false;   // the pointer was not null
		std::string bytes;
	};

	class ResourceManager
	{
	  public:
		std::vector<std::string> getResourcePaths(const Host& host)
		{
			auto themeSet = host.themeSet();

			if (mCachedPaths.size() == 0 || mCachedThemeSet != themeSet)
			{
				mCachedThemeSet = themeSet;
				mCachedPaths.clear();
				mResourcePathCache.clear();

				// check if theme overrides default resources
				const std::string userThemes = host.userThemesPath();
				if (!userThemes.empty())
				{
					std::string themePath = userThemes + "/" + themeSet + "/resources";
					if (host.isDirectory(themePath))
						mCachedPaths.push_back(themePath);
				}

				const std::string themes = host.themesPath();
				if (!themes.empty())
				{
					std::string roThemePath = themes + "/" + themeSet + "/resources";
					if (host.isDirectory(roThemePath))
						mCachedPaths.push_back(roThemePath);
				}

				// user data dir
				mCachedPaths.push_back(host.dataPath() + "/resources");

				// executable dir, for builds run from the source tree
				const std::string esPath = host.emulationStationPath();
				const std::string exePath = host.exePath();
				mCachedPaths.push_back(esPath + "/resources");
				if (esPath != exePath)
					mCachedPaths.push_back(exePath + "/resources");

				// installed resources ($XDG_DATA_DIRS/emulationstation/resources)
				for (const auto& dir : host.systemDataPaths())
					mCachedPaths.push_back(dir + "/resources");

				// check in cwd
				auto cwd = host.cwdPath() + "/resources";
				if (std::find(mCachedPaths.cbegin(), mCachedPaths.cend(), cwd) == mCachedPaths.cend())
					mCachedPaths.push_back(cwd);
			}

			return mCachedPaths;
		}

		std::string getResourcePath(const std::string& path, const Host& host)
		{
			// check if this is a resource file
			if (path.size() < 2 || path[0] != ':' || path[1] != '/')
				return path;

			auto cached = mResourcePathCache.find(path);
			if (cached != mResourcePathCache.end())
				return cached->second;

			for (const auto& testPath : getResourcePaths(host))
			{
				std::string test = testPath + "/" + &path[2];
				if (host.exists(test))
				{
					mResourcePathCache[path] = test;
					return test;
				}
			}

			host.log(Level::Debug, "Resource path not found: " + path);
			mResourcePathCache[path] = path;

			// not a resource, return unmodified path
			return path;
		}

		Data getFileData(const std::string& path, const Host& host)
		{
			// check if its a resource
			const std::string respath = getResourcePath(path, host);

			if (host.exists(respath))
			{
				std::string bytes;
				std::string error;
				if (host.readFile(respath, bytes, error))
					return { true, bytes };

				host.log(Level::Error, "Failed to open file: '" + respath + "': " + error);
			}

			// if the file doesn't exist, return an "empty" ResourceData
			return {};
		}

		bool fileExists(const std::string& path, const Host& host)
		{
			// Animated Gifs : Check if the extension contains a ',' -> If it's the case, we have the multi-image index as argument
			const size_t dot = path.rfind('.');
			if (dot != std::string::npos && path.find(',', dot) != std::string::npos)
			{
				auto idx = path.rfind(',');
				if (idx != std::string::npos)
					return fileExists(path.substr(0, idx), host);
			}

			const char first = path.empty() ? '\0' : path[0];
			if (first != ':' && first != '~' && first != '/')
				return host.exists(path);

			// if it exists as a resource file, return true
			if (getResourcePath(path, host) != path)
				return true;

			return host.exists(host.canonicalPath(path));
		}

	  private:
		std::vector<std::string> mCachedPaths;
		std::string mCachedThemeSet;
		std::unordered_map<std::string, std::string> mResourcePathCache;
	};
}   // namespace OldResourceManager

#endif   // ES_TESTS_REFERENCE_OLD_RESOURCE_MANAGER_H
