#include "CollectionSystemManager.h"    // toggle
#include "CollectionSystemInternal.h"   // toggle

#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"   // toggle
#include "utils/StringUtil.h"
#include "views/gamelist/IGameListView.h"
#include "views/ViewController.h"
#include "FileData.h"          // toggle
#include "FileSorts.h"         // toggle
#include "FileFilterIndex.h"   // toggle
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include <pugixml/src/pugixml.hpp>
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"   // toggle
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

bool CollectionSystemManager::toggleGameInCollection(FileData* file, const std::string& collectionName)   // toggle
{
	if (file->getType() != GAME)   // toggle
		return false;              // toggle

	bool adding = true;

	std::string name = file->getName();                                                                 // toggle
	bool isFavoriteCollection = (Utils::String::compareIgnoreCase(collectionName, "favorites") == 0);   // toggle
	if (isFavoriteCollection)                                                                           // toggle
	{
		auto sourceFile = file->getSourceFileData();   // toggle

		SystemData* sourceSystem = sourceFile->getSystem();   // toggle
		sourceSystem->removeFromIndex(sourceFile);            // toggle

		std::string value = sourceFile->getMetadata(MetaDataId::Favorite);   // toggle
		if (value != "true")                                                 // toggle
			sourceFile->setMetadata(MetaDataId::Favorite, "true");           // toggle
		else
		{
			adding = false;
			sourceFile->setMetadata(MetaDataId::Favorite, "false");   // toggle
		}

		sourceSystem->addToIndex(sourceFile);   // toggle
		saveToGamelistRecovery(sourceFile);     // toggle
		refreshCollectionSystems(sourceFile);   // toggle

		auto view = ViewController::get()->getGameListView(sourceSystem, false);
		if (view != nullptr && view->hasFileDataEntry(sourceFile))   // toggle
			view->onFileChanged(sourceFile, FILE_METADATA_CHANGED);
	}
	else
	{
		auto it = mCustomCollectionSystemsData.find(collectionName);
		if (it == mCustomCollectionSystemsData.cend())
			return false;

		CollectionSystemData* collectionSystemData = &it->second;
		if (!collectionSystemData->isPopulated)
			populateCustomCollection(collectionSystemData);

		std::string key = file->getFullPath();
		SystemData* sysData = collectionSystemData->system;
		FolderData* rootFolder = sysData->getRootFolder();
		FileData* collectionEntry = rootFolder->FindByPath(key);

		SystemData* systemViewToUpdate = getSystemToView(sysData);
		if (collectionEntry != nullptr)
		{
			adding = false;
			// remove from index
			sysData->removeFromIndex(collectionEntry);
			// remove from bundle index as well, if needed
			if (systemViewToUpdate != sysData)
				systemViewToUpdate->removeFromIndex(collectionEntry);

			auto view = ViewController::get()->getGameListView(systemViewToUpdate, false);
			if (view != nullptr)
				view.get()->remove(collectionEntry);
			else
				delete collectionEntry;
		}
		else
		{
			// we didn't find it here, we should add it
			CollectionFileData* newGame = new CollectionFileData(file->getSourceFileData(), sysData);
			rootFolder->addChild(newGame);
			sysData->addToIndex(newGame);

			auto view = ViewController::get()->getGameListView(systemViewToUpdate, false);
			if (view != nullptr)
				view->onFileChanged(systemViewToUpdate->getRootFolder(), FILE_SORTED);

			// add to bundle index as well, if needed
			if (systemViewToUpdate != sysData)
				systemViewToUpdate->addToIndex(newGame);
		}

		updateCollectionFolderMetadata(sysData);
		collectionSystemData->needsSave = true;
	}

	std::string trstring;

	if (adding)
		trstring = Utils::String::format(_("Added '%s' to '%s'").c_str(), Utils::String::removeParenthesis(name).c_str(), Utils::String::toUpper(collectionName).c_str());
	else
		trstring = Utils::String::format(_("Removed '%s' from '%s'").c_str(), Utils::String::removeParenthesis(name).c_str(), Utils::String::toUpper(collectionName).c_str());

	mWindow->displayNotificationMessage(trstring, 4000);
	return true;
}
