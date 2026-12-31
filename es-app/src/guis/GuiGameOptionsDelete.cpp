#include "guis/GuiGameOptions.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "LocaleES.h"
#include "es_rust_ui_more.h"
#include "SystemData.h"
#include "guis/GuiMsgBox.h"
#include "romm/RommDownloader.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

void GuiGameOptions::deleteGame(FileData* file)
{
	if (file->getType() != GAME)
		return;

	auto sourceFile = file->getSourceFileData();

	auto sys = sourceFile->getSystem();
	if (sys->isGroupChildSystem())
		sys = sys->getParentGroupSystem();

	CollectionSystemManager::get()->deleteCollectionFiles(sourceFile);
	Romm::onGameDeleting(sourceFile);
	sourceFile->deleteGameFiles();

	// Still in RomM: the entry becomes a cloud game again
	if (Romm::onGameDeleted(sourceFile))
		return;

	auto view = ViewController::get()->getGameListView(sys, false);
	if (view != nullptr)
		view.get()->remove(sourceFile);
	else
	{
		sys->getRootFolder()->removeFromVirtualFolders(sourceFile);
		delete sourceFile;
	}
}

void GuiGameOptions::deleteCollection()
{
	if (!es_collection_can_delete(Utils::RustText::view(getCustomCollectionName()), Utils::RustText::view(CollectionSystemManager::get()->getCustomCollectionsBundle()->getName())))
		return;

	mWindow->pushGui(new GuiMsgBox(mWindow, _("ARE YOU SURE YOU WANT TO DELETE THIS ITEM?"), _("YES"), [this]
	    {
			std::map<std::string, CollectionSystemData> customCollections = CollectionSystemManager::get()->getCustomCollectionSystems();
			auto customCollection = customCollections.find(getCustomCollectionName());
			if (customCollection == customCollections.cend())
				return;

			if (CollectionSystemManager::get()->deleteCustomCollection(&customCollection->second))
			{
				mWindow->renderSplashScreen("");

				CollectionSystemManager::get()->loadEnabledListFromSettings();
				CollectionSystemManager::get()->updateSystemsList();
				ViewController::get()->goToStart();
				ViewController::get()->reloadAll(mWindow);

				mWindow->closeSplashScreen();
			}
			delete this; }, _("NO"), [this]
	    { delete this; }));
}
