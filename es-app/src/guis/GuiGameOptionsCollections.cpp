#include "guis/GuiGameOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "guis/GuiSettings.h"
#include "utils/StringUtil.h"

#include <cstdio>

// Adds the favorites shortcut and the custom-collection shortcuts: games can be toggled in
// Favorites and in every enabled custom collection that is not a dynamic (filtered) collection.
void GuiGameOptions::addCollections()
{
	FileData* game = mGame;
	char trstring[1024];

	snprintf(trstring, 1024, std::string(game->getFavorite() ? _("REMOVE FROM %s") : _("ADD TO %s")).c_str(), _("FAVORITES").c_str());
	mMenu.addEntry(trstring, false, [this, game]
	    {
		CollectionSystemManager::get()->toggleGameInCollection(game, "Favorites");
		close(); });

	// With several targets, offer a picker instead of one entry per
	// collection.
	int addToCollectionCount = 0;
	for (const auto& customCollection : CollectionSystemManager::get()->getCustomCollectionSystems())
		if (customCollection.second.filteredIndex == nullptr && customCollection.second.isEnabled && !CollectionSystemManager::get()->inInCustomCollection(game, customCollection.first))
			addToCollectionCount++;

	if (addToCollectionCount > 1)
	{
		mMenu.addEntry(_("ADD TO CUSTOM COLLECTION..."), false, [this, game]
		    { addToCustomCollectionDialog(game); });
	}

	for (const auto& customCollection : CollectionSystemManager::get()->getCustomCollectionSystems())
	{
		if (customCollection.second.filteredIndex != nullptr || !customCollection.second.isEnabled)
			continue;

		std::string collectionName = customCollection.first;
		bool exists = CollectionSystemManager::get()->inInCustomCollection(game, collectionName);
		if (!exists && addToCollectionCount > 1)
			continue;

		snprintf(trstring, 1024, std::string(exists ? _("REMOVE FROM %s") : _("ADD TO %s")).c_str(), Utils::String::toUpper(collectionName).c_str());
		mMenu.addEntry(trstring, false, [this, game, collectionName]
		    {
			CollectionSystemManager::get()->toggleGameInCollection(game, collectionName);
			close(); });
	}
}
