#include "guis/GuiGamelistOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "es_rust_ui_more.h"
#include "utils/RustText.h"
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
	if (editingSystem == CollectionSystemManager::get()->getCustomCollectionsBundle()->getName())
	{
		FileData* file = getGamelist()->getCursor();
		const bool folder = file->getType() == FOLDER;
		std::string result;
		es_custom_collection_name(Utils::RustText::view(editingSystem), Utils::RustText::view(CollectionSystemManager::get()->getCustomCollectionsBundle()->getName()), folder,
		    Utils::RustText::view(file->getName()), Utils::RustText::view(folder ? "" : file->getSystem()->getName()), &result, Utils::RustText::append);
		return result;
	}
	return editingSystem;
}
