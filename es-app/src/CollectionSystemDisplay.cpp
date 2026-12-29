#include "CollectionSystemManager.h"    // display list
#include "CollectionSystemInternal.h"   // display list

#include "guis/GuiInfoPopup.h"              // collection display
#include "utils/FileSystemUtil.h"           // display list
#include "utils/RustText.h"
#include "utils/StringUtil.h"               // collection display
#include "es_rust_collection_systems.h"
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

static bool hasThemeLogo(const SystemData* system)
{
	const auto theme = system->getTheme();
	if (theme == nullptr)
		return true;   // then nothing says that it has none

	const ThemeData::ThemeElement* logo = theme->getElement("system", "logo", "image");
	return logo != nullptr && logo->has("path") && theme->getSystemThemeFolder() != "default";
}

// Beside the systems, or in the one that has all the collections
EsCollectionPlace CollectionSystemManager::placeOf(const std::string& name, CollectionSystemData& collection)
{
	const std::string grouping = Settings::getInstance()->getString("UseCustomCollectionsSystemEx");
	const bool isPart = collection.decl.isGenreCollection() || collection.decl.isArcadeSubSystem();
	const EsShownCollection shown = { collection.decl.isCustom, isPart, themeFolderExists(name), hasThemeLogo(collection.system),
		collection.decl.displayIfEmpty, collection.system->getRootFolder()->getChildCount() == 0, Utils::RustText::view(grouping) };
	return es_collection_place(&shown);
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

		switch (placeOf(it->first, it->second))
		{
		case ES_COLLECTION_ALONE:
			SystemData::sSystemVector.push_back(it->second.system);
			break;
		case ES_COLLECTION_TOGETHER:
			mCustomCollectionsBundle->getRootFolder()->addChild(it->second.system->getRootFolder());
			if (auto* index = it->second.system->getIndex(false))
				mCustomCollectionsBundle->getIndex(true)->importIndex(index);
			break;
		case ES_COLLECTION_NOWHERE:
			break;
		}
	}
}

/* Auxiliary methods to get available custom collection possibilities */
