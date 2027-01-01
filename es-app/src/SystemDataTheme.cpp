#include "SystemData.h"

#include "es_rust.h"
#include "es_rust_system_data_properties.h"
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
		const auto& meta = getSystemMetadata();
		const bool cheevos = SystemConf::getInstance()->getBool("global.retroachievements");
		const bool netplay = SystemConf::getInstance()->getBool("global.netplay");
		const std::string sortSystems = Settings::getInstance()->getString("SortSystems");
		const std::string architecture = Utils::Platform::getArchString();
		const std::string cheevosUsername = cheevos ? SystemConf::getInstance()->get("global.retroachievements.username") : std::string();
		const std::string netplayUsername = netplay ? SystemConf::getInstance()->get("global.netplay.nickname") : std::string();
		const std::string ratio = Renderer::getAspectRatio();
		const std::string folderViewMode = getFolderViewMode();
		const std::string unknownYear = _("Unknown");
		const EsSystemThemeVariables values = {
			Settings::getInstance()->getBool("ShowHelpPrompts"),
			Settings::DrawClock(),
			Utils::RustText::view(architecture),
			cheevos,
			Utils::RustText::view(cheevosUsername),
			netplay,
			Utils::RustText::view(netplayUsername),
			static_cast<int32_t>(Renderer::getScreenWidth()),
			static_cast<int32_t>(Renderer::getScreenHeight()),
			Utils::RustText::view(ratio),
			Renderer::isVerticalScreen(),
			isCheevosSupported(),
			isCollection(),
			isNetplaySupported(),
			isCurrentFeatureSupported(EmulatorFeatures::autosave),
			sortSystems == "hardware" || sortSystems == "hardware-year",
			Utils::RustText::view(meta.hardwareType),
			Utils::RustText::view(meta.manufacturer),
			isGameSystem(),
			Settings::getInstance()->getBool("CollectionShowSystemInfo"),
			Utils::RustText::view(folderViewMode),
			meta.releaseYear,
			Utils::RustText::view(unknownYear),
		};
		es_system_theme_variables(&values, &sysData, [](void* out, EsText name, EsText value) noexcept
		    { (*static_cast<std::map<std::string, std::string>*>(out))[Utils::RustText::text(name)] = Utils::RustText::text(value); });

		std::vector<std::string> propertyNames;
		es_system_property_names(&propertyNames, Utils::RustText::addItem);
		for (const std::string& property : propertyNames)
		{
			auto name = "system." + property;
			if (sysData.find(name) == sysData.cend())
				sysData.insert(std::pair<std::string, std::string>(name, getProperty(property).toString()));
		}

		mTheme->loadFile(getThemeFolder(), sysData, path);
	}
	catch (ThemeException& e)
	{
		LOG(LogError) << e.what();
		mTheme = std::make_shared<ThemeData>();   // reset to empty
	}
}
