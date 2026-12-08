#include "guis/GuiGamelistOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"

void GuiGamelistOptions::setupCollections(bool isInRelevancyMode)
{
	if (isInRelevancyMode)
		return;

	std::map<std::string, CollectionSystemData> customCollections = CollectionSystemManager::get()->getCustomCollectionSystems();
	auto customCollection = customCollections.find(getCustomCollectionName());

	if (customCollection != customCollections.cend())
	{
		if (customCollection->second.filteredIndex != nullptr)
		{
			mMenu.addGroup(_("DYNAMIC COLLECTION"));

			std::string filterInfo;
			if (customCollection->second.filteredIndex->isFiltered())
				filterInfo = customCollection->second.filteredIndex->getDisplayLabel(true);

			if (!filterInfo.empty())
				mMenu.addWithDescription(_("EDIT DYNAMIC COLLECTION FILTERS"), filterInfo, nullptr, std::bind(&GuiGamelistOptions::editCollectionFilters, this));
			else
				mMenu.addEntry(_("EDIT DYNAMIC COLLECTION FILTERS"), false, std::bind(&GuiGamelistOptions::editCollectionFilters, this));
		}
		else
			mMenu.addGroup(_("CUSTOM COLLECTION"));

		mMenu.addEntry(_("DELETE COLLECTION"), false, std::bind(&GuiGamelistOptions::deleteCollection, this));
	}
	else if ((!mSystem->isCollection() || mSystem->getName() == "all") && mSystem->getIndex(false) != nullptr)
	{
		mMenu.addGroup(_("COLLECTION"));
		mMenu.addEntry(_("CREATE NEW DYNAMIC COLLECTION"), false, std::bind(&GuiGamelistOptions::createNewCollectionFilter, this));
	}
}
