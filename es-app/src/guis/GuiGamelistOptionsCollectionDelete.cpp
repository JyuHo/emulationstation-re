#include "guis/GuiGamelistOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "es_rust_ui_more.h"
#include "guis/GuiMsgBox.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "Window.h"

// Deleting a collection asks for confirmation, then reloads the systems and the
// game lists once the collection manager removed the directory.
void GuiGamelistOptions::deleteCollection()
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
				mWindow->renderSplashScreen();

				CollectionSystemManager::get()->loadEnabledListFromSettings();
				CollectionSystemManager::get()->updateSystemsList();
				ViewController::get()->goToStart();
				ViewController::get()->reloadAll();

				mWindow->closeSplashScreen();
				delete this;
			} }, _("NO"), nullptr));
}
