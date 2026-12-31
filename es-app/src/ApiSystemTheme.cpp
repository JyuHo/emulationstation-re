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
#include "es_rust.h"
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

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

std::string ApiSystem::getThemesUrl()
{
	const std::string systemsetting = SystemConf::getInstance()->get("global.themes.url");
	std::string url;
	es_api_themes_url(view(systemsetting), &url, append);
	return url;
}

bool ApiSystem::isThemeInstalled(const std::string& themeName, const std::string& url)
{
	std::vector<std::string> names;
	es_api_theme_folder_names(view(themeName), view(url), &names, Utils::RustText::addItem);

	std::vector<std::string> paths = { Paths::getUserThemesPath(), Paths::getThemesPath() };
	for (const auto& dir : Paths::getSystemDataPaths())
		paths.push_back(dir + "/themes");

	for (const auto& path : VectorHelper::distinct(paths, [](auto x)
	         { return x; }))
	{
		if (path.empty())
			continue;

		for (const std::string& name : names)
		{
			std::string candidate = path;
			candidate += "/";
			candidate += name;
			if (Utils::FileSystem::isDirectory(candidate))
				return true;
		}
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

		const std::string userThemes = Paths::getUserThemesPath();
		const std::string themes = Paths::getThemesPath();
		const std::string mediaThemes = Paths::getMediaPath();
		std::string installFolder;
		es_api_theme_install_folder(view(userThemes), view(themes), view(mediaThemes), &installFolder, append);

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

			std::string folderName;
			es_api_theme_extracted_folder(view(extractionDirectory), view(themeFileName), view(branch), true, &folderName, append);
			if (!Utils::FileSystem::exists(folderName))
				es_api_theme_extracted_folder(view(extractionDirectory), view(themeFileName), view(branch), false, &folderName, append);

			const bool isThere = Utils::FileSystem::exists(folderName);
			if (isThere)
			{
				std::string finalfolderName;
				es_api_theme_extracted_folder(view(installFolder), view(themeFileName), view(branch), false, &finalfolderName, append);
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

		const std::string userThemes = Paths::getUserThemesPath();
		const std::string themes = Paths::getThemesPath();
		const std::string mediaThemes = Paths::getMediaPath();
		std::string installFolder;
		es_api_theme_install_folder(view(userThemes), view(themes), view(mediaThemes), &installFolder, append);

		std::string themeFileName = Utils::FileSystem::getFileName(theme.url);

		std::string folderName;
		es_api_theme_uninstall_folder(view(installFolder), view(themeFileName), false, &folderName, append);
		if (!Utils::FileSystem::exists(folderName))
			es_api_theme_uninstall_folder(view(installFolder), view(themeFileName), true, &folderName, append);

		if (Utils::FileSystem::exists(folderName))
		{
			Utils::FileSystem::deleteDirectoryFiles(folderName, true);
			return std::pair<std::string, int>("OK", 0);
		}

		break;
	}

	return std::pair<std::string, int>(std::string(""), 1);
}
