#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "es_rust_collection_systems.h"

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
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

SystemData* CollectionSystemManager::getSystemToView(SystemData* sys)
{
	FileData* rootFolder = sys->getRootFolder();
	FolderData* bundleRootFolder = mCustomCollectionsBundle->getRootFolder();

	const bool sysFoundInBundle = bundleRootFolder->FindByPath(rootFolder->getKey()) != nullptr;
	switch (es_collection_view(sysFoundInBundle, sys->isCollection(), sys->isGroupChildSystem()))
	{
	case ES_COLLECTION_VIEW_BUNDLE:
		return mCustomCollectionsBundle;
	case ES_COLLECTION_VIEW_PARENT_GROUP:
		return sys->getParentGroupSystem();
	default:
		return sys;
	}
}

/* Handles loading a collection system, creating an empty one, and populating on demand */
// loads Automatic Collection systems (All, Favorites, Last Played)
void CollectionSystemManager::initAutoCollectionSystems()
{
	for (const auto& item : mCollectionSystemDeclsIndex)
		if (!item.second.isCustom)
			createNewCollectionEntry(item.second.name, item.second);
}

// this may come in handy if at any point in time in the future we want to
// automatically generate metadata for a folder
