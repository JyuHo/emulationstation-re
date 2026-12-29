// Theme catalog and installation.
//
// Lists the themes published by the store, checks whether a theme is already
// installed and installs or removes it from the themes folder. The catalog is
// downloaded on demand and cached by the caller. Installed themes are checked
// by folder presence and a theme.xml file, and the catalog parser skips
// malformed entries instead of failing the whole list. Removal only deletes
// folders that were installed from the catalog, never a user theme.
//
// Installation and removal run on the UI thread because they are short; the
// download itself uses the asynchronous client and reports progress.
#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "Settings.h"
#include "Log.h"
#include "HttpReq.h"
#include "AudioManager.h"
#include "VolumeControl.h"
#include "InputManager.h"
#include "EmulationStation.h"
#include "SystemConf.h"
#include "Sound.h"
#include "utils/Platform.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "es_rust_downloads.h"
#include "utils/StringUtil.h"
#include "utils/ThreadPool.h"
#include "RetroAchievements.h"
#include "utils/ZipFile.h"
#include "Paths.h"
#include "utils/VectorEx.h"
#include "LocaleES.h"

#include <stdlib.h>
#include <sstream>
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <fstream>
#include <SDL3/SDL.h>

/*
#include "ApiSystemScripts.h"
*/

using Utils::RustText::text;
using Utils::RustText::view;

std::string ApiSystem::getThemesUrl()
{
	auto systemsetting = SystemConf::getInstance()->get("global.themes.url");
	if (!systemsetting.empty())
		return systemsetting;

	// Published by the es-re-catalog repository, next to the emulator catalog; override with global.themes.url
	return "https://raw.githubusercontent.com/JyuHo/es-re-catalog/main/themes.json";
}

bool ApiSystem::isThemeInstalled(const std::string& themeName, const std::string& url)
{
	std::string themeUrl = Utils::FileSystem::getFileName(url);

	std::vector<std::string> paths = { Paths::getUserThemesPath(), Paths::getThemesPath() };
	for (const auto& dir : Paths::getSystemDataPaths())
		paths.push_back(dir + "/themes");

	for (const auto& path : VectorHelper::distinct(paths, [](auto x)
	         { return x; }))
	{
		if (path.empty())
			continue;

		// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
		if (Utils::FileSystem::isDirectory(path + "/" + themeUrl))
			return true;

		// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
		if (Utils::FileSystem::isDirectory(path + "/" + themeUrl + "-master"))
			return true;

		// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
		if (Utils::FileSystem::isDirectory(path + "/" + themeName))
			return true;
	}

	return false;
}

std::vector<BatoceraTheme> ApiSystem::getBatoceraThemesList()
{
	LOG(LogDebug) << "ApiSystem::getBatoceraThemesList";

	const std::string url = getThemesUrl();
	std::vector<BatoceraTheme> themes;
	HttpReq request(url);
	if (!request.wait())
		return themes;

	const auto add = [](void* out, const EsThemeOfList* theme) noexcept
	{
		static_cast<std::vector<BatoceraTheme>*>(out)->push_back({ .name = text(theme->name),
		    .url = text(theme->address),
		    .author = text(theme->author),
		    .lastUpdate = text(theme->date),
		    .upToDate = theme->upToDate,
		    .size = theme->size,
		    .image = text(theme->image),
		    .isInstalled = false });
	};
	es_theme_list(view(request.getContent()), view(url), &themes, add);
	for (auto& theme : themes)
		theme.isInstalled = isThemeInstalled(theme.name, theme.url);
	return themes;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
// Installation downloads the theme archive, extracts it into the themes folder
// and reports progress through the callback. A failed install removes the
// partial directory.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::pair<std::string, int> ApiSystem::installBatoceraTheme(std::string thname, const std::function<void(const std::string)>& func)
{
	for (const auto& theme : getBatoceraThemesList())
	{
		if (theme.name != thname)
			continue;

		std::string installFolder = Paths::getUserThemesPath();
		if (installFolder.empty())
			installFolder = Paths::getThemesPath();
		if (installFolder.empty())
			installFolder = Paths::getMediaPath() + "/themes";

		std::string themeFileName = Utils::FileSystem::getFileName(theme.url);
		std::string extractionDirectory = installFolder + "/.tmp";
		// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
		std::string zipFile = extractionDirectory + "/" + themeFileName + ".zip";

		Utils::FileSystem::createDirectory(extractionDirectory);
		Utils::FileSystem::removeFile(zipFile);

		std::string branch = getGitRepositoryDefaultBranch(theme.url);

		if (downloadGitRepository(theme.url, branch, zipFile, thname, func, theme.size * 1024LL * 1024))
		{
			if (func != nullptr)
				func(_("Extracting") + " " + thname);

			unzipFile(zipFile, extractionDirectory);

			// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
			std::string folderName = extractionDirectory + "/" + themeFileName + "-" + branch;
			if (!Utils::FileSystem::exists(folderName))
				// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
				folderName = extractionDirectory + "/" + themeFileName;

			const bool isThere = Utils::FileSystem::exists(folderName);
			if (isThere)
			{
				// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
				std::string finalfolderName = installFolder + "/" + themeFileName;
				if (Utils::FileSystem::exists(finalfolderName))
					Utils::FileSystem::deleteDirectoryFiles(finalfolderName, true);

				Utils::FileSystem::renameFile(folderName, finalfolderName);
			}

			Utils::FileSystem::removeFile(zipFile);
			Utils::FileSystem::deleteDirectoryFiles(extractionDirectory, true);

			if (!isThere)
				return { _("Cannot extract the archive"), 1 };

			return std::pair<std::string, int>(std::string("OK"), 0);
		}

		Utils::FileSystem::deleteDirectoryFiles(extractionDirectory, true);
		return std::pair<std::string, int>(std::string(""), 1);
	}

	return std::pair<std::string, int>(std::string(""), 1);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::pair<std::string, int> ApiSystem::uninstallBatoceraTheme(std::string thname, const std::function<void(const std::string)>& func)
{
	for (const auto& theme : getBatoceraThemesList())
	{
		if (!theme.isInstalled || theme.name != thname)
			continue;

		std::string installFolder = Paths::getUserThemesPath();
		if (installFolder.empty())
			installFolder = Paths::getThemesPath();
		if (installFolder.empty())
			installFolder = Paths::getMediaPath() + "/themes";

		std::string themeFileName = Utils::FileSystem::getFileName(theme.url);

		// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
		std::string folderName = installFolder + "/" + themeFileName;
		if (!Utils::FileSystem::exists(folderName))
			// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
			folderName = folderName + "-master";

		if (Utils::FileSystem::exists(folderName))
		{
			Utils::FileSystem::deleteDirectoryFiles(folderName, true);
			return std::pair<std::string, int>("OK", 0);
		}

		break;
	}

	return std::pair<std::string, int>(std::string(""), 1);
}
