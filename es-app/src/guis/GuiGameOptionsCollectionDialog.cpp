#include "guis/GuiGameOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "guis/GuiSettings.h"
#include "utils/StringUtil.h"

void GuiGameOptions::addToCustomCollectionDialog(FileData* game)
{

	auto pThis = this;

	GuiSettings* msgBox = new GuiSettings(mWindow, _("ADD TO CUSTOM COLLECTION..."));
	msgBox->setTag("popup");

	for (const auto& customCollection : CollectionSystemManager::get()->getCustomCollectionSystems())
	{
		if (customCollection.second.filteredIndex != nullptr || !customCollection.second.isEnabled)
			continue;

		std::string collectionName = customCollection.first;
		if (CollectionSystemManager::get()->inInCustomCollection(game, collectionName))
			continue;

		msgBox->addEntry(Utils::String::toUpper(collectionName), false, [pThis, msgBox, collectionName, game]
		    {
							auto parent = pThis;
							CollectionSystemManager::get()->toggleGameInCollection(game, collectionName);
							msgBox->close();
							parent->close(); });
	}

	mWindow->pushGui(msgBox);
}
