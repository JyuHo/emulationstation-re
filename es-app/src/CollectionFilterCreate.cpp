// Saved filter collections (.xcc).
//
// A CollectionFilter is a FileFilterIndex persisted next to the user
// collections. It stores the active filter keys for every filter type plus
// the optional system restriction, so a collection view can be restored
// exactly as the user left it. This file covers creation and the small
// system-scope accessors; XML reading and writing live in the companion
// CollectionFilterLoad.cpp and CollectionFilterSave.cpp files.
#include "FileFilterIndex.h"
#include "romm/RommCatalog.h"

#include "utils/StringUtil.h"
#include "views/UIModeController.h"
#include "FileData.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#include <pugixml/src/pugixml.hpp>

#include "SystemData.h"
#include "FileData.h"
#include "CollectionSystemManager.h"
#include "Genres.h"
#include "SystemConf.h"
#include "FileTag.h"

#define UNKNOWN_LABEL "UNKNOWN"
#define INCLUDE_UNKNOWN false;

// Creates an empty collection filter with the given display name.
// The filter is written immediately so the file exists before the gamelist
// starts adding games to it.
bool CollectionFilter::create(const std::string& name)
{
	mName = name;
	mPath = getCollectionsFolder() + "/" + mName + ".xcc";
	return save();
}

// Seeds the collection from a game system: the system name becomes the only
// selected system and the source filter index is imported as the initial
// state. Only real game systems are remembered; collections and the virtual
// "all" system deliberately stay unrestricted.

bool CollectionFilter::createFromSystem(const std::string& name, SystemData* system)
{
	FileFilterIndex* filter = system->getFilterIndex();
	if (filter == nullptr)
		return false;

	mSystemFilter.clear();

	if (system != nullptr && !system->isCollection() && system->isGameSystem() && system->getName() != "all")
		mSystemFilter.insert(system->getName());

	resetIndex();

	mTextFilter = filter->mTextFilter;
	importIndex(filter);

	for (auto& it : mFilterDecl)
	{
		FilterDataDecl& filterData = it.second;
		*(filterData.filteredByRef) = (filterData.currentFilteredKeys->size() > 0);
	}

	mName = name;
	mPath = getCollectionsFolder() + "/" + mName + ".xcc";

	return save();
}
