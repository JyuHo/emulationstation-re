// What is true of the list: Rust tells the entries of its menu from it (rust/es-utils/src/option_menus/list.rs).
#include "guis/GuiGamelistOptions.h"

#include "ApiSystem.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "Settings.h"
#include "ThemeData.h"
#include "es_rust_option_menus.h"
#include "views/UIModeController.h"
#include "views/gamelist/ISimpleGameListView.h"

namespace
{
	// The fact, if it is true
	uint32_t fact(uint32_t name, bool isTrue)
	{
		return isTrue ? name : 0;
	}

	uint32_t collectionFacts(SystemData* system, const std::string& name)
	{
		const auto collections = CollectionSystemManager::get()->getCustomCollectionSystems();
		const auto collection = collections.find(name);
		if (collection != collections.cend())
			return ES_LIST_CUSTOM | fact(ES_LIST_DYNAMIC, collection->second.filteredIndex != nullptr);
		return fact(ES_LIST_CAN_COLLECT, (!system->isCollection() || system->getName() == "all") && system->getIndex(false) != nullptr);
	}

	// The options of the emulators, and the profile of the keys, are the ones of a real game
	uint32_t optionFacts(SystemData* system, FileData* game)
	{
		if (!ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS))
			return 0;
		if (!system->hasFeatures() && !system->hasEmulatorSelection())
			return 0;
		return ES_LIST_SYSTEM_OPTIONS | fact(ES_LIST_KEYS, game->hasKeyboardMapping()) |
		    fact(ES_LIST_SYSTEM_KEYS, game->getSourceFileData()->getSystem()->getKeyboardMapping().isValid());
	}
}   // namespace

// The sort of a folder of collections is not kept, and it has no emulator
bool GuiGamelistOptions::isRealGame() const
{
	if (fromPlaceholder)
		return false;
	if (mCursor->getType() != FOLDER)
		return true;
	return !static_cast<FolderData*>(mCursor)->isVirtualStorage() && mSystem->getName() != CollectionSystemManager::get()->getCustomCollectionsBundle()->getName();
}

uint32_t GuiGamelistOptions::facts()
{
	const auto index = mSystem->getIndex(false);
	const bool isSearch = index != nullptr && index->hasRelevency();
	const bool isFull = UIModeController::getInstance()->isUIModeFull();

	return (isSearch ? ES_LIST_SEARCH : collectionFacts(mSystem, getCustomCollectionName())) | fact(ES_LIST_FULL, isFull) |
	    (isFull && isRealGame() ? optionFacts(getOptionsSystem(), mCursor) : 0) |
	    fact(ES_LIST_NO_FILTERS, Settings::getInstance()->getBool("ForceDisableFilters")) |
	    fact(ES_LIST_FILTERED, index != nullptr && index->isFiltered()) |
	    fact(ES_LIST_SIMPLE_VIEW, dynamic_cast<ISimpleGameListView*>(getGamelist()) != nullptr) |
	    fact(ES_LIST_STYLES, mSystem->getTheme()->getViewsOfTheme().size() > 2);
}
