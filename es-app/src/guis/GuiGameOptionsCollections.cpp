#include "guis/GuiGameOptions.h"

#include "CollectionSystemManager.h"
#include "es_rust_ui_more.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

#include <cstdio>
#include <vector>

// Adds the favorites shortcut and the custom-collection shortcuts: games can be toggled in
// Favorites and in every enabled custom collection that is not a dynamic (filtered) collection.
void GuiGameOptions::addCollections()
{
	FileData* game = mGame;
	const auto customCollections = CollectionSystemManager::get()->getCustomCollectionSystems();
	std::vector<EsGameCollectionInfo> collections;
	collections.reserve(customCollections.size());
	for (const auto& [name, collection] : customCollections)
		collections.push_back({ Utils::RustText::view(name), collection.filteredIndex != nullptr, collection.isEnabled,
		    CollectionSystemManager::get()->inInCustomCollection(game, name) });

	struct Context
	{
		GuiGameOptions* page;
		FileData* game;
	} context = { this, game };

	es_game_collection_entries(game->getFavorite(), collections.data(), collections.size(), &context,
	    [](void* out, const EsGameCollectionEntry* entry)
	    {
		    auto* context = static_cast<Context*>(out);
		    GuiGameOptions* page = context->page;
		    if (entry->kind == EsGameCollectionEntryKind::Picker)
		    {
			    page->mMenu.addEntry(settingsRowText(entry->label), false, [page, game = context->game]
			        { page->addToCustomCollectionDialog(game); });
			    return;
		    }

		    char trstring[1024];
		    snprintf(trstring, 1024, settingsRowText(entry->label).c_str(), settingsRowText(entry->target).c_str());
		    const std::string collection = Utils::RustText::text(entry->collection);
		    page->mMenu.addEntry(trstring, false, [page, game = context->game, collection]
		        {
			        CollectionSystemManager::get()->toggleGameInCollection(game, collection);
			        page->close(); });
	    });
}
