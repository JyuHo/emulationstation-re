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

void FileFilterIndex::addToIndex(FileData* game)
{
	game->detectLanguageAndRegion(false);

	manageGenreEntryInIndex(game);
	manageFamilyEntryInIndex(game);
	managePlayerEntryInIndex(game);
	managePubDevEntryInIndex(game);
	manageYearEntryInIndex(game);
	manageLangEntryInIndex(game);
	manageRegionEntryInIndex(game);
}

void FileFilterIndex::removeFromIndex(FileData* game)
{
	manageGenreEntryInIndex(game, true);
	manageFamilyEntryInIndex(game, true);
	managePlayerEntryInIndex(game, true);
	managePubDevEntryInIndex(game, true);
	manageYearEntryInIndex(game, true);
	manageLangEntryInIndex(game, true);
	manageRegionEntryInIndex(game, true);
}

void FileFilterIndex::setFilter(FilterIndexType type, std::vector<std::string>* values)
{
	// test if it exists before setting
	if (type == NONE)
	{
		clearAllFilters();
		return;
	}

	auto it = mFilterDecl.find(type);
	if (it == mFilterDecl.cend())
		return;

	FilterDataDecl& filterData = it->second;
	*(filterData.filteredByRef) = values != nullptr && values->size() > 0;
	filterData.currentFilteredKeys->clear();

	if (values == nullptr)
		return;

	for (const auto& value : *values)
		if (filterData.allIndexKeys->find(value) != filterData.allIndexKeys->cend())   // check if exists
			filterData.currentFilteredKeys->insert(value);
}

std::unordered_set<std::string>* FileFilterIndex::getFilter(FilterIndexType type)
{
	std::vector<std::string> ret;
	auto it = mFilterDecl.find(type);
	if (it == mFilterDecl.cend())
		return nullptr;

	FilterDataDecl& filterData = it->second;
	if (!(*(filterData.filteredByRef)))
		return nullptr;

	return filterData.currentFilteredKeys;
}

void FileFilterIndex::clearAllFilters()
{
	mUseRelevency = false;
	mTextFilter = "";

	for (auto& it : mFilterDecl)
	{
		FilterDataDecl& filterData = it.second;
		*(filterData.filteredByRef) = false;
		filterData.currentFilteredKeys->clear();
	}
	return;
}

void FileFilterIndex::resetFilters()
{
	clearAllFilters();
	setUIModeFilters();
}

void FileFilterIndex::setUIModeFilters()
{
	if (Settings::getInstance()->getBool("ForceDisableFilters"))
		return;

	if (UIModeController::getInstance()->isUIModeKid())
	{
		filterByKidGame = true;
		std::vector<std::string> val = { "TRUE" };
		setFilter(KIDGAME_FILTER, &val);
	}
}

bool FileFilterIndex::isKeyBeingFilteredBy(const std::string& key, FilterIndexType type)
{
	auto it = mFilterDecl.find(type);
	if (it == mFilterDecl.cend())
		return false;

	auto keys = it->second.currentFilteredKeys;
	return keys->find(key) != keys->cend();
}
