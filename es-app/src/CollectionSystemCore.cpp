#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "views/gamelist/IGameListView.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "FileSorts.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include <pugixml/src/pugixml.hpp>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

CollectionSystemManager* CollectionSystemManager::get()
{
	assert(sInstance);
	return sInstance;
}

void CollectionSystemManager::init(Window* window)
{
	deinit();
	sInstance = new CollectionSystemManager(window);
}

void CollectionSystemManager::deinit()
{
	if (sInstance)
	{
		delete sInstance;
		sInstance = nullptr;
	}
}

void CollectionSystemManager::saveCustomCollection(SystemData* sys)
{
	const std::string& name = sys->getName();
	auto games = sys->getRootFolder()->getChildren();
	bool found = mCustomCollectionSystemsData.find(name) != mCustomCollectionSystemsData.cend();
	if (found)
	{
		CollectionSystemData sysData = mCustomCollectionSystemsData.at(name);
		if (sysData.needsSave)
		{
			std::string relativeTo = Paths::getRootPath();

			std::string text;
			for (auto iter = games.cbegin(); iter != games.cend(); ++iter)
			{
				std::string path = (*iter)->getKey();

				// Allow collection items to be portable, relative to home
				path = Utils::FileSystem::createRelativePath(path, relativeTo, true);

				text += path + "\n";
			}

			const std::string configFile = getCustomCollectionConfigPath(name);
			if (!Utils::FileSystem::replaceFile(configFile, text))
				LOG(LogError) << "Unable to save " << configFile;
		}
	}
	else
	{
		LOG(LogError) << "Couldn't find collection to save! " << name;
	}
}

/* Methods to load all Collections into memory, and handle enabling the active ones */
// loads all Collection Systems
void CollectionSystemManager::loadCollectionSystems()
{
	initAutoCollectionSystems();

	CollectionSystemDecl decl = mCollectionSystemDeclsIndex[myCollectionsName];
	mCustomCollectionsBundle = createNewCollectionEntry(decl.name, decl, false);

	initCustomCollectionSystems();
	loadEnabledListFromSettings();
}

// loads settings
void CollectionSystemManager::loadEnabledListFromSettings()
{
	// we parse the auto collection settings list
	std::vector<std::string> autoSelected = Utils::String::split(Settings::getInstance()->getString("CollectionSystemsAuto"), ',', true);

	// iterate the map
	for (auto& item : mAutoCollectionSystemsData)
		item.second.isEnabled = (std::find(autoSelected.cbegin(), autoSelected.cend(), item.first) != autoSelected.cend());

	// we parse the custom collection settings list
	std::vector<std::string> customSelected = Utils::String::split(Settings::getInstance()->getString("CollectionSystemsCustom"), ',', true);

	// iterate the map
	for (auto& item : mCustomCollectionSystemsData)
		item.second.isEnabled = (std::find(customSelected.cbegin(), customSelected.cend(), item.first) != customSelected.cend());
}

// updates enabled system list in System View
void CollectionSystemManager::updateSystemsList()
{
	updateSystemsFromTheme();

	auto sortMode = Settings::getInstance()->getString("SortSystems");
	bool sortByManufacturer = SystemData::IsManufacturerSupported && sortMode == "manufacturer";
	bool sortByHardware = SystemData::IsManufacturerSupported && sortMode == "hardware";
	bool sortByHardwareYear = SystemData::IsManufacturerSupported && sortMode == "hardware-year";
	bool sortByReleaseDate = SystemData::IsManufacturerSupported && sortMode == "releaseDate";
	bool sortBySubgroup = SystemData::IsManufacturerSupported && sortMode == "subgroup";

	// remove all Collection Systems
	removeCollectionsFromDisplayedSystems();

	std::unordered_map<std::string, FileData*> map;
	if (std::ranges::any_of(mCustomCollectionSystemsData, [](const auto& item)
	        { return item.second.isEnabled; }))
		getAllGamesCollection()->getRootFolder()->createChildrenByFilenameMap(map);

	// add custom enabled ones
	addEnabledCollectionsToDisplayedSystems(&mCustomCollectionSystemsData, &map);

	if (!sortMode.empty() && !sortByManufacturer && !sortByHardware && !sortByHardwareYear && !sortByReleaseDate && !sortBySubgroup)
		std::sort(SystemData::sSystemVector.begin(), SystemData::sSystemVector.end(), systemByAlphaSort);

	// add auto enabled ones
	addEnabledCollectionsToDisplayedSystems(&mAutoCollectionSystemsData, &map);

	// Add custom collections bundle to the system list, if there are items
	if (mCustomCollectionsBundle->getRootFolder()->getChildren().size() > 0)
		SystemData::sSystemVector.push_back(mCustomCollectionsBundle);

	if (!sortMode.empty())
	{
		if (sortByManufacturer)
			std::sort(SystemData::sSystemVector.begin(), SystemData::sSystemVector.end(), systemByManufacurerSort);
		else if (sortByHardware)
			std::sort(SystemData::sSystemVector.begin(), SystemData::sSystemVector.end(), systemByHardwareSort);
		else if (sortByHardwareYear)
			std::sort(SystemData::sSystemVector.begin(), SystemData::sSystemVector.end(), systemByHardwareYearSort);
		else if (sortByReleaseDate)
			std::sort(SystemData::sSystemVector.begin(), SystemData::sSystemVector.end(), systemByReleaseDate);
		else if (sortBySubgroup)
			std::sort(SystemData::sSystemVector.begin(), SystemData::sSystemVector.end(), systemBySubgroupSort);

		// Move RetroPie / Retrobat system to end
		for (auto sysIt = SystemData::sSystemVector.cbegin(); sysIt != SystemData::sSystemVector.cend();)
		{
			if ((*sysIt)->getName() == "retropie" || (*sysIt)->getName() == "retrobat")
			{
				SystemData* retroPieSystem = (*sysIt);
				sysIt = SystemData::sSystemVector.erase(sysIt);
				SystemData::sSystemVector.push_back(retroPieSystem);
				break;
			}
			else
				sysIt++;
		}
	}
}

/* Methods to manage collection files related to a source FileData */
// updates all collection files related to the source file
