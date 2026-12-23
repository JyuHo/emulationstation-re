#include "CollectionSystemManager.h"    // display list
#include "CollectionSystemInternal.h"   // display list

#include "guis/GuiInfoPopup.h"              // collection display
#include "utils/FileSystemUtil.h"           // display list
#include "utils/StringUtil.h"               // collection display
#include "views/gamelist/IGameListView.h"   // collection display
#include "views/ViewController.h"           // collection display
#include "FileData.h"                       // collection display
#include "FileSorts.h"                      // collection display
#include "FileFilterIndex.h"                // collection display
#include "Log.h"                            // collection display
#include "Settings.h"                       // collection display
#include "SystemData.h"                     // display list
#include "ThemeData.h"                      // collection display
#include "LocaleES.h"
#include <pugixml/src/pugixml.hpp>
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"   // display list
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

void CollectionSystemManager::removeCollectionsFromDisplayedSystems()   // display list
{
	// remove all Collection Systems
	for (auto sysIt = SystemData::sSystemVector.cbegin(); sysIt != SystemData::sSystemVector.cend();)   // display list
	{
		if ((*sysIt)->isCollection())                         // display list
			sysIt = SystemData::sSystemVector.erase(sysIt);   // display list
		else
			sysIt++;
	}

	if (mCustomCollectionsBundle == nullptr)   // display list
		return;                                // display list

	// remove all custom collections in bundle
	// this should not delete the objects from memory!
	FolderData* customRoot = mCustomCollectionsBundle->getRootFolder();   // display list
	std::vector<FileData*> mChildren = customRoot->getChildren();
	for (auto it = mChildren.cbegin(); it != mChildren.cend(); it++)   // display list
		customRoot->removeChild(*it);

	// clear index
	mCustomCollectionsBundle->resetIndex();   // display list
	// remove view so it's re-created as needed
	ViewController::get()->removeGameListView(mCustomCollectionsBundle);   // display list
}

void CollectionSystemManager::addEnabledCollectionsToDisplayedSystems(std::map<std::string, CollectionSystemData>* colSystemData, std::unordered_map<std::string, FileData*>* pMap)   // display list
{
	if (Settings::getInstance()->getBool("ThreadedLoading"))   // display list
	{
		std::vector<CollectionSystemData*> collectionsToPopulate;                  // display list
		for (auto it = colSystemData->begin(); it != colSystemData->end(); it++)   // display list
			if (it->second.isEnabled && !it->second.isPopulated)                   // display list
				collectionsToPopulate.push_back(&(it->second));                    // display list

		if (collectionsToPopulate.size() > 1)   // display list
		{
			getAllGamesCollection();

			Utils::ThreadPool pool("addEnabledCollectionsToDisplayedSystems", -(int)(std::min(collectionsToPopulate.size(), (size_t)4)));

			for (auto collection : collectionsToPopulate)
			{
				// getAllGamesCollection just filled "all": a second time would list every game twice
				if (collection->isPopulated)
					continue;

				if (collection->decl.isCustom)
					pool.queueWorkItem([this, collection, pMap]
					    { populateCustomCollection(collection, pMap); });
				else
					pool.queueWorkItem([this, collection]
					    { populateAutoCollection(collection); });
			}

			pool.wait();
		}
	}

	// add auto enabled ones
	for (auto it = colSystemData->begin(); it != colSystemData->end(); it++)
	{
		if (!it->second.isEnabled)
			continue;

		if (it->second.system->getTheme() == nullptr)
			it->second.system->loadTheme();

		// check if populated, otherwise populate
		if (!it->second.isPopulated)
		{
			if (it->second.decl.isCustom)
				populateCustomCollection(&(it->second), pMap);
			else
				populateAutoCollection(&(it->second));
		}

		bool groupableCollection = it->second.decl.isCustom;

		// For Genre & Arcade auto-collections without theme Folder : Check if system logo exist. If not : allow CustomCollections Bundle
		if (!it->second.decl.isCustom && !themeFolderExists(it->first) && (it->second.decl.isGenreCollection() || it->second.decl.isArcadeSubSystem()))
		{
			if (it->second.system != nullptr && it->second.system->getTheme() != nullptr)
			{
				auto theme = it->second.system->getTheme();
				const ThemeData::ThemeElement* logoElem = theme->getElement("system", "logo", "image");
				if (logoElem == nullptr || !logoElem->has("path") || theme->getSystemThemeFolder() == "default")
					groupableCollection = true;
			}
		}

		auto useCustomCollectionsSystemEx = Settings::getInstance()->getString("UseCustomCollectionsSystemEx");
		bool addToSystemVector = useCustomCollectionsSystemEx == "false" || (useCustomCollectionsSystemEx != "true" && themeFolderExists(it->first));

		// check if it has its own view
		if (!groupableCollection || addToSystemVector)   // themeFolderExists(it->first) || !Settings::getInstance()->getBool("UseCustomCollectionsSystem"))
		{
			if (it->second.decl.displayIfEmpty || it->second.system->getRootFolder()->getChildren().size() > 0)
			{
				// exists theme folder, or we chose not to bundle it under the custom-collections system
				// so we need to create a view
				if (it->second.isEnabled)
					SystemData::sSystemVector.push_back(it->second.system);
			}
		}
		else
		{
			FileData* newSysRootFolder = it->second.system->getRootFolder();
			mCustomCollectionsBundle->getRootFolder()->addChild(newSysRootFolder);

			auto idx = it->second.system->getIndex(false);
			if (idx != nullptr)
				mCustomCollectionsBundle->getIndex(true)->importIndex(idx);
		}
	}
}

/* Auxiliary methods to get available custom collection possibilities */
