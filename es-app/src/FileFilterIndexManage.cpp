// Incremental index maintenance.
//
// Each manage*EntryInIndex() helper keeps one filtered-keys map in sync when a
// game is added or removed. The generic manageIndexEntry() performs the
// insert/erase and applies the UNKNOWN fallback consistently.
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

void FileFilterIndex::manageLangEntryInIndex(FileData* game, bool remove)
{
	std::string key = getIndexableKey(game, LANG_FILTER, false);
	if (key.empty() || key == UNKNOWN_LABEL)
		manageIndexEntry(&langIndexAllKeys, UNKNOWN_LABEL, remove, true);
	else
		for (const auto& val : Utils::String::split(key, ','))
			manageIndexEntry(&langIndexAllKeys, val, remove);
}

void FileFilterIndex::manageRegionEntryInIndex(FileData* game, bool remove)
{
	std::string key = getIndexableKey(game, REGION_FILTER, false);
	if (key.empty() || key == UNKNOWN_LABEL)
		manageIndexEntry(&regionIndexAllKeys, UNKNOWN_LABEL, remove, true);
	else
		for (const auto& val : Utils::String::split(key, ','))
			manageIndexEntry(&regionIndexAllKeys, val, remove);
}

void FileFilterIndex::manageFamilyEntryInIndex(FileData* game, bool remove)
{
	std::string key = getIndexableKey(game, FAMILY_FILTER, false);
	if (!key.empty() && key != UNKNOWN_LABEL)
		manageIndexEntry(&familyIndexAllKeys, key, remove);
}

void FileFilterIndex::manageGenreEntryInIndex(FileData* game, bool remove)
{
	for (const auto& key : Genres::getGenreFiltersNames(&game->getMetadata()))
		manageIndexEntry(&genreIndexAllKeys, key, remove);
}

void FileFilterIndex::managePlayerEntryInIndex(FileData* game, bool remove)
{
	if (remove || !playersIndexAllKeys.empty())
		return;

	for (int i = 1; i < 10; i++)
		playersIndexAllKeys.insert(std::pair<std::string, int>(std::to_string(i), 1));
}

void FileFilterIndex::managePubDevEntryInIndex(FileData* game, bool remove)
{
	std::string pub = getIndexableKey(game, PUBDEV_FILTER, false);
	std::string dev = getIndexableKey(game, PUBDEV_FILTER, true);

	// flag for including unknowns
	bool includeUnknown = INCLUDE_UNKNOWN;
	bool unknownPub = false;
	bool unknownDev = false;

	if (pub == UNKNOWN_LABEL)
		unknownPub = true;

	if (dev == UNKNOWN_LABEL)
		unknownDev = true;

	if (!includeUnknown && unknownDev && unknownPub)
	{
		// no valid rating info found
		return;
	}

	if (unknownDev && unknownPub)
	{
		// if no info at all
		manageIndexEntry(&pubDevIndexAllKeys, pub, remove);
	}
	else
	{
		if (!unknownDev)
		{
			// if no info at all
			manageIndexEntry(&pubDevIndexAllKeys, dev, remove);
		}
		if (!unknownPub)
		{
			// if no info at all
			manageIndexEntry(&pubDevIndexAllKeys, pub, remove);
		}
	}
}

void FileFilterIndex::manageYearEntryInIndex(FileData* game, bool remove)
{
	manageIndexEntry(&yearIndexAllKeys, getIndexableKey(game, YEAR_FILTER, false), remove);
}

void FileFilterIndex::manageIndexEntry(std::map<std::string, int>* index, const std::string& key, bool remove, bool forceUnknown)
{
	bool includeUnknown = INCLUDE_UNKNOWN;
	if (!includeUnknown && key == UNKNOWN_LABEL && !forceUnknown)
		return;

	if (remove)
	{
		// removing entry
		if (index->find(key) == index->cend())
		{
			// this shouldn't happen
			LOG(LogInfo) << "Couldn't find entry in index! " << key;
		}
		else
		{
			(index->at(key))--;
			if (index->at(key) <= 0)
				index->erase(key);
		}

		return;
	}

	// adding entry
	if (index->find(key) == index->cend())
		(*index)[key] = 1;
	else
		(index->at(key))++;
}

void FileFilterIndex::clearIndex(std::map<std::string, int> indexMap)
{
	indexMap.clear();
}
