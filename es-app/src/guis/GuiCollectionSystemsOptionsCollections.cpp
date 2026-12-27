// The lists of collections in the page of the collections.
#include "guis/GuiCollectionSystemsOptions.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "LocaleES.h"
#include "guis/CollectionsPageLists.h"
#include "guis/SettingsRow.h"

#include <set>

void GuiCollectionSystemsOptions::addAutomaticCollections()
{
	auto* manager = CollectionSystemManager::get();
	std::set<std::string> arcadeSystems;   // the ones that have a game
	for (const FileData* game : manager->getArcadeCollection()->getRootFolder()->getFilesRecursive(GAME))
		arcadeSystems.insert(game->getMetadata(MetaDataId::ArcadeSystemName));

	std::vector<const CollectionSystemData*> collections;
	std::vector<EsListedCollection> listed;
	const auto& all = manager->getAutoCollectionSystems();
	for (const auto& decl : CollectionSystemManager::getSystemDecls())
	{
		const auto it = all.find(decl.name);
		if (it == all.cend())
			continue;

		const CollectionSystemData& collection = it->second;
		const bool hasGames = collection.isPopulated ? !collection.system->getRootFolder()->getChildren().empty() : arcadeSystems.contains(decl.themeFolder);
		collections.push_back(&collection);
		listed.push_back({ static_cast<int32_t>(collection.decl.type), collection.decl.displayIfEmpty, hasGames });
	}

	using Rows = std::vector<std::pair<size_t, std::string>>;
	Rows rows;
	es_collections_shown({ listed.data(), listed.size() }, &rows, [](void* out, size_t place, EsRowLabel group)
	    { static_cast<Rows*>(out)->emplace_back(place, group.text.length > 0 ? settingsRowText(group) : ""); });

	mAutomatic = std::make_shared<Names>(mWindow, _("SELECT COLLECTIONS"), true);
	mAutomatic->addGroup(_("AUTOMATIC COLLECTIONS"));
	for (const auto& [place, group] : rows)
	{
		if (!group.empty())
			mAutomatic->addGroup(group);
		const CollectionSystemData& collection = *collections[place];
		mAutomatic->add(collection.decl.longName, collection.decl.name, collection.isEnabled, false);
		mAutomaticNames.push_back(collection.decl.name);
	}
	addWithLabel(_("AUTOMATIC GAME COLLECTIONS"), mAutomatic);
}

void GuiCollectionSystemsOptions::addCustomCollections()
{
	const auto collections = CollectionSystemManager::get()->getCustomCollectionSystems();
	mCustom = std::make_shared<Names>(mWindow, _("SELECT COLLECTIONS"), true);
	for (const bool isDynamic : { false, true })
	{
		mCustom->addGroup(isDynamic ? _("DYNAMIC COLLECTIONS") : _("EDITABLE COLLECTIONS"));
		for (const auto& [name, collection] : collections)
		{
			if ((collection.filteredIndex != nullptr) != isDynamic)
				continue;
			mCustom->add(collection.decl.longName, collection.decl.name, collection.isEnabled, false);
			mCustomNames.push_back(collection.decl.name);
		}
	}
	if (mCustom->size() > 0)
		addWithLabel(_("CUSTOM GAME COLLECTIONS"), mCustom);
}
