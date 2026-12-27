#include "guis/GuiGamelistOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "views/gamelist/IGameListView.h"

// The entry says which filters make the collection
void GuiGamelistOptions::addCollectionFilters()
{
	const auto customCollections = CollectionSystemManager::get()->getCustomCollectionSystems();
	const auto index = customCollections.at(getCustomCollectionName()).filteredIndex;

	std::string filterInfo;
	if (index->isFiltered())
		filterInfo = index->getDisplayLabel(true);

	if (!filterInfo.empty())
		mMenu.addWithDescription(_("EDIT DYNAMIC COLLECTION FILTERS"), filterInfo, nullptr, std::bind(&GuiGamelistOptions::editCollectionFilters, this));
	else
		mMenu.addEntry(_("EDIT DYNAMIC COLLECTION FILTERS"), false, std::bind(&GuiGamelistOptions::editCollectionFilters, this));
}

std::string GuiGamelistOptions::getCustomCollectionName()
{
	std::string editingSystem = mSystem->getName();

	// need to check if we're editing the collections bundle, as we will want to edit the selected collection within
	if (editingSystem == CollectionSystemManager::get()->getCustomCollectionsBundle()->getName())
	{
		FileData* file = getGamelist()->getCursor();
		// do we have the cursor on a specific collection?
		if (file->getType() == FOLDER)
			return file->getName();

		return file->getSystem()->getName();
	}

	return editingSystem;
}
