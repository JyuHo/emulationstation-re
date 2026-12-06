#include "CollectionSystemManager.h"    // collection config
#include "CollectionSystemInternal.h"   // collection config

#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"   // collection config
#include "utils/StringUtil.h"
#include "views/gamelist/IGameListView.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "FileSorts.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"   // collection config
#include "ThemeData.h"    // collection config
#include "LocaleES.h"
#include <pugixml/src/pugixml.hpp>
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"   // collection config
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"   // collection config

std::vector<std::string> CollectionSystemManager::getSystemsFromConfig()   // collection config
{
	std::vector<std::string> systems;                 // collection config
	std::string path = SystemData::getConfigPath();   // collection config

	if (!Utils::FileSystem::exists(path))   // collection config
	{
		return systems;   // collection config
	}

	pugi::xml_document doc;
	pugi::xml_parse_result res = doc.load_file(WINSTRINGW(path).c_str());   // collection config

	if (!res)   // collection config
	{
		return systems;   // collection config
	}

	// actually read the file
	pugi::xml_node systemList = doc.child("systemList");   // collection config

	if (!systemList)   // collection config
	{
		return systems;   // collection config
	}

	for (pugi::xml_node system = systemList.child("system"); system; system = system.next_sibling("system"))   // collection config
	{
		// theme folder
		std::string themeFolder = system.child("theme").text().get();   // collection config
		systems.push_back(themeFolder);                                 // collection config
	}
	std::sort(systems.begin(), systems.end());   // collection config
	return systems;                              // collection config
}

// gets all folders from the current theme path
void CollectionSystemManager::updateSystemsFromTheme()   // collection config
{
	std::vector<std::string> systems;   // collection config

	auto themeSets = ThemeData::getThemeSets();   // collection config
	if (themeSets.empty())                        // collection config
	{
		mSystemsFromTheme = std::move(systems);   // collection config
		return;                                   // collection config
	}

	std::map<std::string, ThemeSet>::const_iterator set = themeSets.find(Settings::getInstance()->getString("ThemeSet"));   // collection config
	if (set == themeSets.cend())                                                                                            // collection config
	{
		// currently selected theme set is missing, so just pick the first available set
		set = themeSets.cbegin();   // collection config
		Settings::getInstance()->setString("ThemeSet", set->first);
	}

	std::string themePath = set->second.path;
	if (Utils::FileSystem::exists(themePath))
	{
		// Read supported custom collections names from 'collections.info' file
		if (Utils::FileSystem::exists(themePath + "/collections.info"))
		{
			for (const auto& line : Utils::FileSystem::readAllLines(themePath + "/collections.info"))
			{
				if (line.empty() || line.find('#') == 0 || line.find(';') == 0 || line.find('/') == 0)
					continue;

				systems.push_back(line);
			}
		}

		auto dirContent = Utils::FileSystem::getDirContent(themePath);
		for (const auto& file : dirContent)
		{
			if (!Utils::FileSystem::isDirectory(file))
				continue;

			//... here you have a directory
			std::string folder = Utils::FileSystem::getFileName(file);
			if (Utils::FileSystem::exists(set->second.getThemePath(folder)))
				systems.push_back(folder);
		}

		std::sort(systems.begin(), systems.end());
	}

	mSystemsFromTheme = std::move(systems);
}

// returns the unused folders from current theme path
std::vector<std::string> CollectionSystemManager::getUnusedSystemsFromTheme()
{
	// get used systems in es_systems.cfg
	std::vector<std::string> systemsInUse = getSystemsFromConfig();
	// get available folders in theme
	std::vector<std::string> themeSys = mSystemsFromTheme;
	// get folders assigned to custom collections
	std::vector<std::string> autoSys = getCollectionThemeFolders(false);
	// get folder assigned to custom collections
	std::vector<std::string> customSys = getCollectionThemeFolders(true);
	// get folders assigned to user collections
	std::vector<std::string> userSys = getUserCollectionThemeFolders();
	// add them all to the list of systems in use
	systemsInUse.insert(systemsInUse.cend(), autoSys.cbegin(), autoSys.cend());
	systemsInUse.insert(systemsInUse.cend(), customSys.cbegin(), customSys.cend());
	systemsInUse.insert(systemsInUse.cend(), userSys.cbegin(), userSys.cend());

	for (auto sysIt = themeSys.cbegin(); sysIt != themeSys.cend();)
	{
		if (std::find(systemsInUse.cbegin(), systemsInUse.cend(), *sysIt) != systemsInUse.cend())
		{
			sysIt = themeSys.erase(sysIt);
		}
		else
		{
			sysIt++;
		}
	}
	return themeSys;
}

// returns which collection config files exist in the user folder
std::vector<std::string> CollectionSystemManager::getCollectionsFromConfigFolder()
{
	std::vector<std::string> systems;
	std::string configPath = getCollectionsFolder();

	if (Utils::FileSystem::exists(configPath))
	{
		Utils::FileSystem::stringList dirContent = Utils::FileSystem::getDirContent(configPath);
		for (Utils::FileSystem::stringList::const_iterator it = dirContent.cbegin(); it != dirContent.cend(); ++it)
		{
			if (Utils::FileSystem::isRegularFile(*it))
			{
				// it's a file
				std::string filename = Utils::FileSystem::getFileName(*it);

				// need to confirm filename matches config format
				if (filename != "custom-.cfg" && Utils::String::startsWith(filename, "custom-") && Utils::String::endsWith(filename, ".cfg"))
				{
					filename = filename.substr(7, filename.size() - 11);
					systems.push_back(filename);
				}
				else if (Utils::FileSystem::getExtension(filename) == ".xcc")
				{
					filename = Utils::FileSystem::getStem(filename);
					systems.push_back(filename);
				}
				else
					LOG(LogInfo) << "Found non-collection config file in collections folder: " << filename;
			}
		}
	}
	return systems;
}

// returns the theme folders for Automatic Collections (All, Favorites, Last Played) or generic Custom Collections folder
std::vector<std::string> CollectionSystemManager::getCollectionThemeFolders(bool custom)
{
	std::vector<std::string> systems;

	for (auto& item : mCollectionSystemDeclsIndex)
		if (item.second.isCustom == custom)
			systems.push_back(item.second.themeFolder);

	return systems;
}

// returns the theme folders in use for the user-defined Custom Collections
std::vector<std::string> CollectionSystemManager::getUserCollectionThemeFolders()
{
	std::vector<std::string> systems;
	systems.reserve(mCustomCollectionSystemsData.size());

	for (auto& item : mCustomCollectionSystemsData)
		systems.push_back(item.second.decl.themeFolder);

	return systems;
}

// returns whether a specific folder exists in the theme
bool CollectionSystemManager::themeFolderExists(const std::string& folder)
{
	return std::find(mSystemsFromTheme.cbegin(), mSystemsFromTheme.cend(), folder) != mSystemsFromTheme.cend();
}

bool CollectionSystemManager::includeFileInAutoCollections(FileData* file)
{
	// we exclude non-game files from collections (i.e. "kodi", entries from non-game systems)
	// if/when there are more in the future, maybe this can be a more complex method, with a proper list
	// but for now a simple string comparison is more performant
	if (file->getName() != "kodi" && file->getSystem()->isGameSystem() && !file->getSystem()->hasPlatformId(PlatformIds::PLATFORM_IGNORE))
		return true;

	return false;
}
