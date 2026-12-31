#include "guis/GuiGameOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "es_rust_ui_more.h"
#include "guis/GuiSettings.h"
#include "utils/StringUtil.h"

void GuiGameOptions::addToCustomCollectionDialog(FileData* game)
{
	auto pThis = this;

	GuiSettings* msgBox = new GuiSettings(mWindow, _("ADD TO CUSTOM COLLECTION..."));
	msgBox->setTag("popup");

	for (const auto& customCollection : CollectionSystemManager::get()->getCustomCollectionSystems())
	{
		const bool isIncluded = CollectionSystemManager::get()->inInCustomCollection(game, customCollection.first);
		if (!es_collection_dialog_wanted(customCollection.second.filteredIndex == nullptr, customCollection.second.isEnabled, isIncluded))
			continue;

		const std::string collectionName = customCollection.first;
		msgBox->addEntry(Utils::String::toUpper(collectionName), false, [pThis, msgBox, collectionName, game]
		    {
			    CollectionSystemManager::get()->toggleGameInCollection(game, collectionName);
			    msgBox->close();
			    pThis->close(); });
	}

	mWindow->pushGui(msgBox);
}
