#include "SystemData.h"
#include "SystemDataInternal.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include "SystemConf.h"
#include "romm/RommCatalog.h"
#include "utils/FileSystemUtil.h"
#include "utils/ThreadPool.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Gamelist.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Settings.h"
#include "ThemeData.h"
#include "views/UIModeController.h"
#include <fstream>
#include "Window.h"
#include "LocaleES.h"
#include "utils/StringUtil.h"
#include "utils/Randomizer.h"
#include "views/ViewController.h"
#include "ThreadedHasher.h"
#include <unordered_set>
#include <algorithm>
#include <functional>
#include "SaveStateRepository.h"
#include "Paths.h"
#include "SystemRandomPlaylist.h"
#include "ThemeData.h"

using namespace Utils;

std::string SystemData::getConfigPath()
{
	using Utils::RustText::view;

	const std::string customPath = Paths::getConfigPath() + "/es_systems_custom.cfg";
	const std::string fallback = Paths::getConfigPath() + "/es_systems.cfg";
	const std::string found = Paths::findSystemFile("es_systems.cfg");
	// Not found: point to the user file, so that the error message tells where to put it
	return Utils::RustText::text(es_system_config_path(view(customPath), Utils::FileSystem::exists(customPath), view(found), view(fallback)));
}

std::string SystemData::getGamelistPath(bool forWrite) const
{
	using Utils::RustText::view;

	const std::string rootPath = mRootFolder->getPath() + "/gamelist.xml";
	const bool rootExists = Utils::FileSystem::exists(rootPath);
	const std::string localPath = Paths::getDataPath() + "/gamelists/" + mMetadata.name + "/gamelist.xml";
	const bool localExists = Utils::FileSystem::exists(localPath);

	std::string path;
	es_system_gamelist_path(view(mRootFolder->getPath()), view(mMetadata.name), view(Paths::getDataPath()), rootExists, localExists, &path, Utils::RustText::append);
	if (forWrite && !rootExists && !localExists)
		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(path));

	return path;
}

std::string SystemData::getThemePath() const
{
	// where we check for themes, in order:
	// 1. [SYSTEM_PATH]/theme.xml
	// 2. system theme from currently selected theme set [CURRENT_THEME_PATH]/[SYSTEM]/theme.xml
	// 3. default system theme from currently selected theme set [CURRENT_THEME_PATH]/theme.xml

	// first, check game folder
	std::string rootThemePath;
	bool rootExists = false;
	if (!mEnvData->mStartPath.empty())
	{
		rootThemePath = mRootFolder->getPath() + "/theme.xml";
		rootExists = Utils::FileSystem::exists(rootThemePath);
	}

	// not in game folder, try system theme in theme sets
	const std::string localThemePath = ThemeData::getThemeFromCurrentSet(mMetadata.themeFolder);
	const bool localExists = Utils::FileSystem::exists(localThemePath);

	std::string path;
	es_system_theme_path(Utils::RustText::view(rootThemePath), rootExists, Utils::RustText::view(localThemePath), localExists, &path, Utils::RustText::append);
	return path;
}

bool SystemData::hasGamelist() const
{
	return (Utils::FileSystem::exists(getGamelistPath(false)));
}

// Loads the theme for this system, resolving the theme folder and applying
// the system-level elements. Missing themes fall back to the default theme.
void SystemData::loadTheme()
{
	mTheme = std::make_shared<ThemeData>();

	std::string path = getThemePath();

	if (!Utils::FileSystem::exists(path))   // no theme available for this platform
		return;

	try
	{
		// build map with system variables for theme to use,
		std::map<std::string, std::string> sysData;

		// Global variables
		sysData["global.help"] = Settings::getInstance()->getBool("ShowHelpPrompts") ? "true" : "false";
		sysData["global.clock"] = Settings::DrawClock() ? "true" : "false";
		sysData["global.architecture"] = Utils::Platform::getArchString();

		sysData["global.cheevos"] = SystemConf::getInstance()->getBool("global.retroachievements") ? "true" : "false";
		sysData["global.cheevos.username"] = SystemConf::getInstance()->getBool("global.retroachievements") ? SystemConf::getInstance()->get("global.retroachievements.username") : "";

		sysData["global.netplay"] = SystemConf::getInstance()->getBool("global.netplay") ? "true" : "false";
		sysData["global.netplay.username"] = SystemConf::getInstance()->getBool("global.netplay") ? SystemConf::getInstance()->get("global.netplay.nickname") : "";

		// Screen
		sysData["screen.width"] = std::to_string(Renderer::getScreenWidth());
		sysData["screen.height"] = std::to_string(Renderer::getScreenHeight());
		sysData["screen.ratio"] = Renderer::getAspectRatio();
		sysData["screen.vertical"] = Renderer::isVerticalScreen() ? "true" : "false";

		// Retrocompatibility
		sysData["cheevos.username"] = SystemConf::getInstance()->getBool("global.retroachievements") ? SystemConf::getInstance()->get("global.retroachievements.username") : "";

		// System variables
		sysData["system.cheevos"] = SystemConf::getInstance()->getBool("global.retroachievements") && (isCheevosSupported() || isCollection()) ? "true" : "false";
		sysData["system.netplay"] = SystemConf::getInstance()->getBool("global.netplay") && isNetplaySupported() ? "true" : "false";
		sysData["system.savestates"] = isCurrentFeatureSupported(EmulatorFeatures::autosave) ? "true" : "false";

		if (Settings::getInstance()->getString("SortSystems") == "hardware" || Settings::getInstance()->getString("SortSystems") == "hardware-year")
			sysData["system.sortedBy"] = Utils::String::proper(getSystemMetadata().hardwareType);
		else
			sysData["system.sortedBy"] = getSystemMetadata().manufacturer;

		auto showSystemName = (!isGameSystem() || isCollection()) && Settings::getInstance()->getBool("CollectionShowSystemInfo");
		if (showSystemName && !isGameSystem() && getFolderViewMode() != "never")
			showSystemName = false;

		sysData["system.showSystemName"] = showSystemName ? "true" : "false";

		if (getSystemMetadata().releaseYear > 0)
		{
			sysData["system.releaseYearOrNull"] = std::to_string(getSystemMetadata().releaseYear);
			sysData["system.releaseYear"] = std::to_string(getSystemMetadata().releaseYear);
		}
		else
			sysData["system.releaseYear"] = _("Unknown");

		for (const auto& property : properties)
		{
			auto name = "system." + property.first;
			if (sysData.find(name) == sysData.cend())
				sysData.insert(std::pair<std::string, std::string>("system." + property.first, property.second(this).toString()));
		}

		// Variables
		/*
		global.architecture
		global.help					( bool )
		global.clock				( bool )
		global.cheevos				( bool )
		global.cheevos.username
		global.netplay				( bool )
		global.netplay.username
		global.language
		screen.width				( float )
		screen.height				( float )
		screen.ratio
		screen.vertical             ( bool )
		system.cheevos				( bool )
		system.netplay				( bool )
		system.savestates			( bool )
		system.fullName
		system.group
		system.hardwareType
		system.manufacturer
		system.name
		system.releaseYear
		system.releaseYearOrNull
		system.sortedBy
		system.theme
		system.command

		lang
		cheevos.username		-> retrocompat
		*/

		mTheme->loadFile(getThemeFolder(), sysData, path);
	}
	catch (ThemeException& e)
	{
		LOG(LogError) << e.what();
		mTheme = std::make_shared<ThemeData>();   // reset to empty
	}
}
