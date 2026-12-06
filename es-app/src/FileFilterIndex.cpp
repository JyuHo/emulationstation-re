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

FileFilterIndex::FileFilterIndex()
    : filterByGenre(false), filterByFamily(false), filterByPlayers(false), filterByPubDev(false), filterByRatings(false), filterByFavorites(false), filterByYear(false), filterByKidGame(false), filterByPlayed(false), filterByLang(false), filterByRegion(false), filterByCheevos(false), filterByVertical(false), filterByLightGun(false), filterByWheel(false), filterByTrackball(false), filterBySpinner(false), filterByHasMedia(false), filterByMissingMedia(false), filterByDownloaded(false), filterByTag(false)
{
	clearAllFilters();
	FilterDataDecl filterDecls[] = {
		// type 				//allKeys 				//filteredBy 		//filteredKeys 				//primaryKey 	//hasSecondaryKey 	//secondaryKey 	//menuLabel
		{ FAVORITES_FILTER, &favoritesIndexAllKeys, &filterByFavorites, &favoritesIndexFilteredKeys, "favorite", false, "", _("FAVORITES") },
		{ GENRE_FILTER, &genreIndexAllKeys, &filterByGenre, &genreIndexFilteredKeys, "genre", true, "genre", _("GENRE") },
		{ TAG_FILTER, &tagIndexAllKeys, &filterByTag, &tagIndexFilteredKeys, "tag", false, "tag", _("TAG") },
		{ FAMILY_FILTER, &familyIndexAllKeys, &filterByFamily, &familyIndexFilteredKeys, "family", false, "", _("FAMILY") },
		{ PLAYER_FILTER, &playersIndexAllKeys, &filterByPlayers, &playersIndexFilteredKeys, "players", false, "", _("PLAYERS") },
		{ PUBDEV_FILTER, &pubDevIndexAllKeys, &filterByPubDev, &pubDevIndexFilteredKeys, "developer", true, "publisher", _("PUBLISHER/DEVELOPER") },
		{ RATINGS_FILTER, &ratingsIndexAllKeys, &filterByRatings, &ratingsIndexFilteredKeys, "rating", false, "", _("RATING") },
		{ YEAR_FILTER, &yearIndexAllKeys, &filterByYear, &yearIndexFilteredKeys, "year", false, "", _("YEAR") },
		{ LANG_FILTER, &langIndexAllKeys, &filterByLang, &langIndexFilteredKeys, "lang", false, "", _("LANGUAGE") },
		{ REGION_FILTER, &regionIndexAllKeys, &filterByRegion, &regionIndexFilteredKeys, "region", false, "", _("REGION") },
		{ KIDGAME_FILTER, &kidGameIndexAllKeys, &filterByKidGame, &kidGameIndexFilteredKeys, "kidgame", false, "", _("KIDGAME") },
		{ PLAYED_FILTER, &playedIndexAllKeys, &filterByPlayed, &playedIndexFilteredKeys, "played", false, "", _("ALREADY PLAYED") },
		{ CHEEVOS_FILTER, &cheevosIndexAllKeys, &filterByCheevos, &cheevosIndexFilteredKeys, "cheevos", false, "", _("HAS ACHIEVEMENTS") },
		{ VERTICAL_FILTER, &verticalIndexAllKeys, &filterByVertical, &verticalIndexFilteredKeys, "vertical", false, "", _("VERTICAL") },
		{ LIGHTGUN_FILTER, &lightGunIndexAllKeys, &filterByLightGun, &lightGunIndexFilteredKeys, "lightgun", false, "", _("LIGHTGUN") },
		{ WHEEL_FILTER, &wheelIndexAllKeys, &filterByWheel, &wheelIndexFilteredKeys, "wheel", false, "", _("STEERING WHEEL") },
		{ TRACKBALL_FILTER, &trackballIndexAllKeys, &filterByTrackball, &trackballIndexFilteredKeys, "trackball", false, "", _("TRACKBALL") },
		{ SPINNER_FILTER, &spinnerIndexAllKeys, &filterBySpinner, &spinnerIndexFilteredKeys, "spinner", false, "", _("SPINNER") },
		{ ROMM_FILTER, &downloadedIndexAllKeys, &filterByDownloaded, &downloadedIndexFilteredKeys, "downloaded", false, "", _("DOWNLOADED") },
		{ HASMEDIA_FILTER, &hasMediasIndexAllKeys, &filterByHasMedia, &hasMediaIndexFilteredKeys, "hasMedia", false, "", _("HAVING MEDIAS") },
		{ MISSING_MEDIA_FILTER, &missingMediasIndexAllKeys, &filterByMissingMedia, &missingMediaIndexFilteredKeys, "missingMedia", false, "", _("MISSING MEDIAS") }
	};

	std::vector<FilterDataDecl> filterDataDecl = std::vector<FilterDataDecl>(filterDecls, filterDecls + sizeof(filterDecls) / sizeof(filterDecls[0]));
	for (auto decl : filterDataDecl)
		mFilterDecl[(int)decl.type] = decl;

	resetIndex();
}

FileFilterIndex::~FileFilterIndex()
{
	resetIndex();
}

std::vector<FilterDataDecl> FileFilterIndex::getFilterDataDecls()
{
	std::vector<FilterDataDecl> ret;
	for (auto it : mFilterDecl)
		ret.push_back(it.second);
	return ret;
}

void FileFilterIndex::copyFrom(FileFilterIndex* indexToImport)
{
	resetFilters();
	clearAllFilters();

	if (indexToImport == nullptr)
		return;

	mTextFilter = indexToImport->mTextFilter;
	mUseRelevency = indexToImport->mUseRelevency;

	for (auto decl : indexToImport->mFilterDecl)
	{
		auto src = mFilterDecl.find(decl.first);
		if (src == mFilterDecl.cend())
			continue;

		for (auto all : *decl.second.allIndexKeys)
			(*src->second.allIndexKeys)[all.first] = all.second;

		for (auto all : *decl.second.currentFilteredKeys)
			(*src->second.currentFilteredKeys).insert(all);

		*src->second.filteredByRef = *decl.second.filteredByRef;
	}
}

void FileFilterIndex::importIndex(FileFilterIndex* indexToImport)
{
	struct IndexImportStructure
	{
		std::map<std::string, int>* destinationIndex;
		std::map<std::string, int>* sourceIndex;
	};

	IndexImportStructure indexStructDecls[] = {
		{ &favoritesIndexAllKeys, &(indexToImport->favoritesIndexAllKeys) },
		{ &genreIndexAllKeys, &(indexToImport->genreIndexAllKeys) },
		{ &familyIndexAllKeys, &(indexToImport->familyIndexAllKeys) },
		{ &playersIndexAllKeys, &(indexToImport->playersIndexAllKeys) },
		{ &pubDevIndexAllKeys, &(indexToImport->pubDevIndexAllKeys) },
		{ &ratingsIndexAllKeys, &(indexToImport->ratingsIndexAllKeys) },
		{ &yearIndexAllKeys, &(indexToImport->yearIndexAllKeys) },
		{ &langIndexAllKeys, &(indexToImport->langIndexAllKeys) },
		{ &regionIndexAllKeys, &(indexToImport->regionIndexAllKeys) },
		{ &kidGameIndexAllKeys, &(indexToImport->kidGameIndexAllKeys) },
		{ &cheevosIndexAllKeys, &(indexToImport->cheevosIndexAllKeys) },
		{ &verticalIndexAllKeys, &(indexToImport->verticalIndexAllKeys) },
		{ &playedIndexAllKeys, &(indexToImport->playedIndexAllKeys) },
		{ &lightGunIndexAllKeys, &(indexToImport->lightGunIndexAllKeys) },
		{ &wheelIndexAllKeys, &(indexToImport->wheelIndexAllKeys) },
		{ &trackballIndexAllKeys, &(indexToImport->trackballIndexAllKeys) },
		{ &spinnerIndexAllKeys, &(indexToImport->spinnerIndexAllKeys) },
		{ &downloadedIndexAllKeys, &(indexToImport->downloadedIndexAllKeys) },
		{ &hasMediasIndexAllKeys, &(indexToImport->hasMediasIndexAllKeys) },
		{ &missingMediasIndexAllKeys, &(indexToImport->missingMediasIndexAllKeys) }
	};

	std::vector<IndexImportStructure> indexImportDecl = std::vector<IndexImportStructure>(indexStructDecls, indexStructDecls + sizeof(indexStructDecls) / sizeof(indexStructDecls[0]));

	for (std::vector<IndexImportStructure>::const_iterator indexesIt = indexImportDecl.cbegin(); indexesIt != indexImportDecl.cend(); ++indexesIt)
	{
		for (std::map<std::string, int>::const_iterator sourceIt = (*indexesIt).sourceIndex->cbegin(); sourceIt != (*indexesIt).sourceIndex->cend(); ++sourceIt)
		{
			if ((*indexesIt).destinationIndex->find((*sourceIt).first) == (*indexesIt).destinationIndex->cend())
			{
				// entry doesn't exist
				(*((*indexesIt).destinationIndex))[(*sourceIt).first] = (*sourceIt).second;
			}
			else
			{
				(*((*indexesIt).destinationIndex))[(*sourceIt).first] += (*sourceIt).second;
			}
		}
	}
}

void FileFilterIndex::resetIndex()
{
	mUseRelevency = false;
	mTextFilter = "";
	clearAllFilters();

	clearIndex(genreIndexAllKeys);
	clearIndex(familyIndexAllKeys);
	clearIndex(playersIndexAllKeys);
	clearIndex(pubDevIndexAllKeys);
	clearIndex(ratingsIndexAllKeys);
	clearIndex(favoritesIndexAllKeys);
	clearIndex(yearIndexAllKeys);
	clearIndex(kidGameIndexAllKeys);
	clearIndex(playedIndexAllKeys);

	clearIndex(langIndexAllKeys);
	clearIndex(regionIndexAllKeys);
	clearIndex(cheevosIndexAllKeys);
	clearIndex(verticalIndexAllKeys);
	clearIndex(lightGunIndexAllKeys);
	clearIndex(wheelIndexAllKeys);
	clearIndex(trackballIndexAllKeys);
	clearIndex(spinnerIndexAllKeys);
	clearIndex(downloadedIndexAllKeys);
	clearIndex(hasMediasIndexAllKeys);
	clearIndex(missingMediasIndexAllKeys);
	clearIndex(tagIndexAllKeys);

	manageIndexEntry(&favoritesIndexAllKeys, "FALSE", false);
	manageIndexEntry(&favoritesIndexAllKeys, "TRUE", false);

	manageIndexEntry(&kidGameIndexAllKeys, "FALSE", false);
	manageIndexEntry(&kidGameIndexAllKeys, "TRUE", false);

	manageIndexEntry(&playedIndexAllKeys, "FALSE", false);
	manageIndexEntry(&playedIndexAllKeys, "TRUE", false);

	manageIndexEntry(&cheevosIndexAllKeys, "FALSE", false);
	manageIndexEntry(&cheevosIndexAllKeys, "TRUE", false);

	manageIndexEntry(&verticalIndexAllKeys, "FALSE", false);
	manageIndexEntry(&verticalIndexAllKeys, "TRUE", false);

	manageIndexEntry(&lightGunIndexAllKeys, "FALSE", false);
	manageIndexEntry(&lightGunIndexAllKeys, "TRUE", false);

	manageIndexEntry(&wheelIndexAllKeys, "FALSE", false);
	manageIndexEntry(&wheelIndexAllKeys, "TRUE", false);

	manageIndexEntry(&trackballIndexAllKeys, "FALSE", false);
	manageIndexEntry(&trackballIndexAllKeys, "TRUE", false);

	manageIndexEntry(&spinnerIndexAllKeys, "FALSE", false);
	manageIndexEntry(&spinnerIndexAllKeys, "TRUE", false);

	// Only offered when RomM games are shown (the filter screen hides filters without values)
	if (Romm::RommCatalog::isActive())
	{
		manageIndexEntry(&downloadedIndexAllKeys, "FALSE", false);
		manageIndexEntry(&downloadedIndexAllKeys, "TRUE", false);
	}

	//	manageIndexEntry(&hasMediasIndexAllKeys, "any", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "image", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "video", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "marquee", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "thumbnail", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "fanart", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "titleshot", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "manual", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "magazine", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "map", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "bezel", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "cartridge", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "boxart", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "boxback", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "wheel", false);
	manageIndexEntry(&hasMediasIndexAllKeys, "mix", false);

	//	manageIndexEntry(&missingMediasIndexAllKeys, "all", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "image", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "video", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "marquee", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "thumbnail", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "fanart", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "titleshot", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "manual", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "magazine", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "map", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "bezel", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "cartridge", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "boxart", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "boxback", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "wheel", false);
	manageIndexEntry(&missingMediasIndexAllKeys, "mix", false);

	manageIndexEntry(&ratingsIndexAllKeys, "1 STAR", false);
	manageIndexEntry(&ratingsIndexAllKeys, "2 STARS", false);
	manageIndexEntry(&ratingsIndexAllKeys, "3 STARS", false);
	manageIndexEntry(&ratingsIndexAllKeys, "4 STARS", false);
	manageIndexEntry(&ratingsIndexAllKeys, "5 STARS", false);

	for (auto value : FileTag::Values())
		manageIndexEntry(&tagIndexAllKeys, value.Name, false);
}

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

	for (auto value : *values)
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

bool FileFilterIndex::isKeyBeingFilteredBy(std::string key, FilterIndexType type)
{
	auto it = mFilterDecl.find(type);
	if (it == mFilterDecl.cend())
		return false;

	auto keys = it->second.currentFilteredKeys;
	return keys->find(key) != keys->cend();
}

std::string FileFilterIndex::getDisplayLabel(bool includeText)
{
	std::string filterInfo;

	if (includeText && !mTextFilter.empty())
		filterInfo = _("SEARCH") + " : " + mTextFilter;

	for (auto decl : getFilterDataDecls())
	{
		auto items = getFilter(decl.type);
		if (items != nullptr && items->size())
		{
			std::string itemsString;
			for (auto item : (*items))
			{
				if (item.empty())
					continue;

				if (!itemsString.empty())
					itemsString += ", ";

				if (decl.type == GENRE_FILTER)
				{
					auto genre = Genres::getGameGenre(item);
					if (genre != nullptr)
					{
						itemsString += genre->getLocalizedName();
						continue;
					}
				}

				itemsString += item;
			}

			if (!itemsString.empty())
			{
				if (!filterInfo.empty())
					filterInfo += ", ";

				filterInfo += decl.menuLabel + " : " + itemsString;
			}
		}
	}

	return filterInfo;
}
