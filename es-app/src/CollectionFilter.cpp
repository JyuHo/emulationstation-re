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
bool CollectionFilter::isFiltered()
{
	return mSystemFilter.size() > 0 || FileFilterIndex::isFiltered();
}

// A collection filter additionally restricts the game to the selected
// systems; the base filter handles text and metadata criteria first.
int CollectionFilter::showFile(FileData* game)
{
	if (game == nullptr)
		return 0;

	if (mSystemFilter.size() > 0 && game->getSourceFileData() != nullptr && game->getSourceFileData()->getSystem() != nullptr)
	{
		std::string system = game->getSourceFileData()->getSystem()->getName();
		if (!isSystemSelected(system))
			return 0;
	}

	return FileFilterIndex::showFile(game);
}

// System scope helpers. An empty set means "every system is allowed", which
// is how collections created from the all-games view behave.
bool CollectionFilter::isSystemSelected(const std::string& name)
{
	if (mSystemFilter.size() == 0)
		return true;

	return mSystemFilter.find(name) != mSystemFilter.cend();
}

void CollectionFilter::setSystemSelected(const std::string& name, bool value)
{
	auto sys = mSystemFilter.find(name);
	if (sys == mSystemFilter.cend())
	{
		if (value)
			mSystemFilter.insert(name);
	}
	else if (!value)
		mSystemFilter.erase(sys);
}

void CollectionFilter::resetSystemFilter()
{
	mSystemFilter.clear();
}
