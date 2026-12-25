#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "es_rust.h"
#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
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

std::string CollectionSystemManager::getValidNewCollectionName(const std::string& inName)
{
	// The themes have a folder for each of them
	std::vector<std::string> names = getSystemsFromConfig();
	for (const auto& folders : { getCollectionThemeFolders(false), getCollectionThemeFolders(true), getUserCollectionThemeFolders() })
		names.insert(names.cend(), folders.cbegin(), folders.cend());
	for (const auto& decl : mCollectionSystemDeclsIndex)
		names.push_back(decl.first);

	std::vector<EsText> used;
	used.reserve(names.size());
	for (const std::string& name : names)
		used.push_back(Utils::RustText::view(name));

	std::string name;
	es_collection_new_name(Utils::RustText::view(inName), { used.data(), used.size() }, &name, Utils::RustText::append);
	if (name != inName)
		LOG(LogInfo) << "Had to change name, from: " << inName << " to: " << name;

	return name;
}

bool CollectionSystemManager::inInCustomCollection(FileData* file, const std::string& collectionName)
{
	auto data = mCustomCollectionSystemsData.find(collectionName);
	if (data == mCustomCollectionSystemsData.cend())
		return false;

	if (!data->second.isPopulated)
		populateCustomCollection(&data->second);

	std::string key = file->getFullPath();
	FolderData* rootFolder = data->second.system->getRootFolder();
	FileData* collectionEntry = rootFolder->FindByPath(key);
	return collectionEntry != nullptr;
}

// Adds or removes a game from a specific collection
