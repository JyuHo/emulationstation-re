#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "es_rust_collection_systems.h"
#include "utils/RustText.h"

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

std::string getFilteredCollectionPath(const std::string& collectionName)
{
	std::string path;
	es_collection_filtered_path(Utils::RustText::view(Paths::getDataPath()), Utils::RustText::view(collectionName), &path, Utils::RustText::append);
	return path;
}

std::string getCustomCollectionConfigPath(const std::string& collectionName)
{
	std::string path;
	es_collection_custom_path(Utils::RustText::view(Paths::getDataPath()), Utils::RustText::view(collectionName), &path, Utils::RustText::append);
	return path;
}

std::string getCollectionsFolder()
{
	std::string folder;
	es_collection_folder(Utils::RustText::view(Paths::getDataPath()), &folder, Utils::RustText::append);
	return folder;
}

bool CollectionSystemManager::isCustomCollection(const std::string& collectionName)
{
	auto data = mCustomCollectionSystemsData.find(collectionName);
	if (data == mCustomCollectionSystemsData.cend())
		return false;

	return data->second.decl.isCustom;
}
