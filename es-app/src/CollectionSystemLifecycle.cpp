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
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

CollectionSystemManager::CollectionSystemManager(Window* window)
    : mWindow(window)
{
	// create a map
	std::vector<CollectionSystemDecl> tempSystemDecl = getSystemDecls();

	for (auto it = tempSystemDecl.cbegin(); it != tempSystemDecl.cend(); ++it)
		mCollectionSystemDeclsIndex[(*it).name] = (*it);

	// creating standard environment data
	mCollectionEnvData = new SystemEnvironmentData;
	mCollectionEnvData->mStartPath = "";
	mCollectionEnvData->mLaunchCommand = "";
	mCollectionEnvData->mPlatformIds.insert(PlatformIds::PLATFORM_IGNORE);

	std::string path = getCollectionsFolder();
	if (!Utils::FileSystem::exists(path))
		Utils::FileSystem::createDirectory(path);

	mCustomCollectionsBundle = nullptr;
}

CollectionSystemManager::~CollectionSystemManager()
{
	removeCollectionsFromDisplayedSystems();

	// iterate the map
	for (auto it = mCustomCollectionSystemsData.cbegin(); it != mCustomCollectionSystemsData.cend(); it++)
	{
		if (it->second.filteredIndex != nullptr)
			delete it->second.filteredIndex;
		else if (it->second.isPopulated)
			saveCustomCollection(it->second.system);

		delete it->second.system;
	}

	for (auto it = mAutoCollectionSystemsData.cbegin(); it != mAutoCollectionSystemsData.cend(); it++)
		delete it->second.system;

	if (mCustomCollectionsBundle != nullptr)
	{
		delete mCustomCollectionsBundle;
		mCustomCollectionsBundle = nullptr;
	}

	if (mCollectionEnvData != nullptr)
	{
		delete mCollectionEnvData;
		mCollectionEnvData = nullptr;
	}

	sInstance = nullptr;
}
