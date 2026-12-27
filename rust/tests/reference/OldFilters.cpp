#include "reference/OldFilters.h"

#include "es_rust.h"
#include "math/Misc.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#define UNKNOWN_LABEL "UNKNOWN"
#define INCLUDE_UNKNOWN false;

namespace OldFilters
{
std::map<int, Genre> genres;
const EsGenres* genreNames = nullptr;
bool isChinese = false;
bool hasRomm = false;
std::vector<std::string> tags;

// GenresQuery.cpp
static std::vector<std::string> getGenreFiltersNames(OldGame* game)
{
	std::vector<std::string> ret;

	auto ids = Utils::String::split(game->getMetadata(MetaDataId::GenreIds), ',', true);
	for (const auto& id : ids)
	{
		auto g = genres.find(Utils::String::toInteger(id));
		if (g != genres.cend())
		{
			if (g->second.parentId != 0 && genres.count(g->second.parentId))
				ret.push_back(std::to_string(g->second.parentId));
			ret.push_back(std::to_string(g->first));
		}
	}

	return ret;
}

std::string genreStringFromIds(const std::vector<std::string>& ids)
{
	std::vector<std::string> ret;

	for (const auto& id : ids)
	{
		auto g = genres.find(Utils::String::toInteger(id));
		if (g != genres.cend())
		{
			if (g->second.parentId != 0 && genres.count(g->second.parentId))
				ret.push_back(genres[g->second.parentId].name + " / " + g->second.name);
			else
				ret.push_back(g->second.name);
		}
	}

	return Utils::String::join(ret, ", ");
}

// FileDataMisc.cpp
std::pair<int, int> OldGame::parsePlayersRange() const
{
	std::string players = getMetadata(MetaDataId::Players);
	if (players.empty())
		return std::pair<int, int>(-1, -1);

	auto key = players;

	int min = 1;

	auto split = key.rfind('+');
	if (split != std::string::npos)
		key = Utils::String::replace(key, "+", "-99999");

	split = key.rfind('-');
	if (split != std::string::npos)
	{
		min = Utils::String::toInteger(key.substr(0, split));
		key = key.substr(split + 1);
	}

	int max = Utils::String::toInteger(key);

	return std::pair<int, int>(min, max);
}

// FileFilterIndex.cpp
FileFilterIndex::FileFilterIndex()
    : filterByGenre(false), filterByFamily(false), filterByPlayers(false), filterByPubDev(false), filterByRatings(false), filterByFavorites(false), filterByYear(false), filterByKidGame(false), filterByPlayed(false), filterByLang(false), filterByRegion(false), filterByCheevos(false), filterByVertical(false), filterByLightGun(false), filterByWheel(false), filterByTrackball(false), filterBySpinner(false), filterByHasMedia(false), filterByMissingMedia(false), filterByDownloaded(false), filterByTag(false)
{
	clearAllFilters();
	FilterDataDecl filterDecls[] = {
{ FAVORITES_FILTER, &favoritesIndexAllKeys, &filterByFavorites, &favoritesIndexFilteredKeys, "favorite", false, "", "FAVORITES" },
    { GENRE_FILTER, &genreIndexAllKeys, &filterByGenre, &genreIndexFilteredKeys, "genre", true, "genre", "GENRE" },
    { TAG_FILTER, &tagIndexAllKeys, &filterByTag, &tagIndexFilteredKeys, "tag", false, "tag", "TAG" },
    { FAMILY_FILTER, &familyIndexAllKeys, &filterByFamily, &familyIndexFilteredKeys, "family", false, "", "FAMILY" },
    { PLAYER_FILTER, &playersIndexAllKeys, &filterByPlayers, &playersIndexFilteredKeys, "players", false, "", "PLAYERS" },
    { PUBDEV_FILTER, &pubDevIndexAllKeys, &filterByPubDev, &pubDevIndexFilteredKeys, "developer", true, "publisher", "PUBLISHER/DEVELOPER" },
    { RATINGS_FILTER, &ratingsIndexAllKeys, &filterByRatings, &ratingsIndexFilteredKeys, "rating", false, "", "RATING" },
    { YEAR_FILTER, &yearIndexAllKeys, &filterByYear, &yearIndexFilteredKeys, "year", false, "", "YEAR" },
    { LANG_FILTER, &langIndexAllKeys, &filterByLang, &langIndexFilteredKeys, "lang", false, "", "LANGUAGE" },
    { REGION_FILTER, &regionIndexAllKeys, &filterByRegion, &regionIndexFilteredKeys, "region", false, "", "REGION" },
    { KIDGAME_FILTER, &kidGameIndexAllKeys, &filterByKidGame, &kidGameIndexFilteredKeys, "kidgame", false, "", "KIDGAME" },
    { PLAYED_FILTER, &playedIndexAllKeys, &filterByPlayed, &playedIndexFilteredKeys, "played", false, "", "ALREADY PLAYED" },
    { CHEEVOS_FILTER, &cheevosIndexAllKeys, &filterByCheevos, &cheevosIndexFilteredKeys, "cheevos", false, "", "HAS ACHIEVEMENTS" },
    { VERTICAL_FILTER, &verticalIndexAllKeys, &filterByVertical, &verticalIndexFilteredKeys, "vertical", false, "", "VERTICAL" },
    { LIGHTGUN_FILTER, &lightGunIndexAllKeys, &filterByLightGun, &lightGunIndexFilteredKeys, "lightgun", false, "", "LIGHTGUN" },
    { WHEEL_FILTER, &wheelIndexAllKeys, &filterByWheel, &wheelIndexFilteredKeys, "wheel", false, "", "STEERING WHEEL" },
    { TRACKBALL_FILTER, &trackballIndexAllKeys, &filterByTrackball, &trackballIndexFilteredKeys, "trackball", false, "", "TRACKBALL" },
    { SPINNER_FILTER, &spinnerIndexAllKeys, &filterBySpinner, &spinnerIndexFilteredKeys, "spinner", false, "", "SPINNER" },
    { ROMM_FILTER, &downloadedIndexAllKeys, &filterByDownloaded, &downloadedIndexFilteredKeys, "downloaded", false, "", "DOWNLOADED" },
    { HASMEDIA_FILTER, &hasMediasIndexAllKeys, &filterByHasMedia, &hasMediaIndexFilteredKeys, "hasMedia", false, "", "HAVING MEDIAS" },
{
	MISSING_MEDIA_FILTER, &missingMediasIndexAllKeys, &filterByMissingMedia, &missingMediaIndexFilteredKeys, "missingMedia", false, "", "MISSING MEDIAS"
}
	};

	std::vector<FilterDataDecl> filterDataDecl = std::vector<FilterDataDecl>(filterDecls, filterDecls + sizeof(filterDecls) / sizeof(filterDecls[0]));
	for (const auto& decl : filterDataDecl)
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
	for (const auto& it : mFilterDecl)
		ret.push_back(it.second);
	return ret;
}

// FileFilterIndexFilters.cpp
void FileFilterIndex::addToIndex(OldGame* game)
{
	manageGenreEntryInIndex(game);
	manageFamilyEntryInIndex(game);
	managePlayerEntryInIndex(game);
	managePubDevEntryInIndex(game);
	manageYearEntryInIndex(game);
	manageLangEntryInIndex(game);
	manageRegionEntryInIndex(game);
}

void FileFilterIndex::removeFromIndex(OldGame* game)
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

void FileFilterIndex::setUIModeFilters() {}

bool FileFilterIndex::isKeyBeingFilteredBy(const std::string& key, FilterIndexType type)
{
	auto it = mFilterDecl.find(type);
	if (it == mFilterDecl.cend())
		return false;

	auto keys = it->second.currentFilteredKeys;
	return keys->find(key) != keys->cend();
}

// FileFilterIndexImport.cpp
// Replaces the whole index with a copy of another one. Used when a saved
// collection is loaded or when a filter is duplicated.
void FileFilterIndex::copyFrom(FileFilterIndex* indexToImport)
{
	resetFilters();
	clearAllFilters();

	if (indexToImport == nullptr)
		return;

	mTextFilter = indexToImport->mTextFilter;
	mUseRelevency = indexToImport->mUseRelevency;

	for (const auto& decl : indexToImport->mFilterDecl)
	{
		auto src = mFilterDecl.find(decl.first);
		if (src == mFilterDecl.cend())
			continue;

		for (const auto& all : *decl.second.allIndexKeys)
			(*src->second.allIndexKeys)[all.first] = all.second;

		for (const auto& all : *decl.second.currentFilteredKeys)
			(*src->second.currentFilteredKeys).insert(all);

		*src->second.filteredByRef = *decl.second.filteredByRef;
	}
}

// Merges the other index into this one without clearing existing entries.
// The text filter is intentionally not copied here; callers decide whether
// the search term should follow the imported state.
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

// Clears every all-keys and filtered-keys map and re-adds the UNKNOWN
// placeholder used by filters that must still list unmatched games.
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
	if (hasRomm)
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

	for (const auto& value : tags)
		manageIndexEntry(&tagIndexAllKeys, value, false);
}

// FileFilterIndexKeys.cpp
std::string FileFilterIndex::getIndexableKey(OldGame* game, FilterIndexType type, bool getSecondary)
{
	std::string key;
	switch (type)
	{
	case LANG_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Language);
		break;
	}

	case REGION_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Region);
		break;
	}

	case FAMILY_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Family);
		break;
	}

	case TAG_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Tags);
		break;
	}

	case GENRE_FILTER:
	{
		key = game->getMetadata(MetaDataId::Genre);
		if (!key.empty())
		{
			auto idx = key.find('/');

			if (!getSecondary && idx != std::string::npos)
				key = Utils::String::trim(key.substr(0, idx));
			else if (getSecondary && idx == std::string::npos)
				key = "";
		}
		break;
	}

	case PLAYER_FILTER:
	{
		if (getSecondary)
			break;

		key = game->getMetadata(MetaDataId::Players);
		break;
	}

	case PUBDEV_FILTER:
	{
		key = game->getMetadata(MetaDataId::Publisher);

		if ((getSecondary && !key.empty()) || (!getSecondary && key.empty()))
			key = game->getMetadata(MetaDataId::Developer);

		break;
	}

	case RATINGS_FILTER:
	{
		int ratingNumber = 0;
		if (getSecondary)
			return UNKNOWN_LABEL;

		std::string ratingString = game->getMetadata(MetaDataId::Rating);
		if (ratingString.empty())
			return UNKNOWN_LABEL;

		float rating = Utils::String::toFloat(ratingString);
		if (rating <= 0.0f)
			return UNKNOWN_LABEL;

		if (rating > 1.0f)
			rating = 1.0f;

		ratingNumber = (int)Math::round(rating * 5);
		return std::to_string(ratingNumber) + " STARS";
	}

	case FAVORITES_FILTER:
	{
		if (game->getType() != GAME)
			return "FALSE";

		key = game->getMetadata(MetaDataId::Favorite);
		break;
	}

	case KIDGAME_FILTER:
	{
		if (game->getType() != GAME)
			return "FALSE";

		key = game->getMetadata(MetaDataId::KidGame);
		break;
	}

	case PLAYED_FILTER:
		return Utils::String::toInteger(game->getMetadata(MetaDataId::PlayCount)) == 0 ? "FALSE" : "TRUE";

	case YEAR_FILTER:
	{
		key = game->getMetadata(MetaDataId::ReleaseDate);
		key = (key.length() >= 4 && key[0] >= '1' && key[0] <= '2') ? key.substr(0, 4) : "";
		break;
	}

	case CHEEVOS_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->hasCheevos() ? "TRUE" : "FALSE";
	}
		/*
		    case HASMEDIA_FILTER:
		    {
		        if (getSecondary)
		            break;

		        if (game->getType() != GAME)
		            return "FALSE";

		        return game->hasAnyMedia() ? "TRUE" : "FALSE";
		    }*/

	case ROMM_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "TRUE";

		return game->isRemote() ? "FALSE" : "TRUE";
	}

	case LIGHTGUN_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isLightGunGame() ? "TRUE" : "FALSE";
	}

	case WHEEL_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isWheelGame() ? "TRUE" : "FALSE";
	}

	case TRACKBALL_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isTrackballGame() ? "TRUE" : "FALSE";
	}

	case SPINNER_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isSpinnerGame() ? "TRUE" : "FALSE";
	}

	case VERTICAL_FILTER:
	{
		if (getSecondary)
			break;

		if (game->getType() != GAME)
			return "FALSE";

		return game->isVerticalArcadeGame() ? "TRUE" : "FALSE";
	}
	default:
		break;
	}

	if (key.empty() || (type == RATINGS_FILTER && key == "0 STARS"))
		return UNKNOWN_LABEL;

	return Utils::String::toUpper(key);
}

// FileFilterIndexManage.cpp
void FileFilterIndex::manageLangEntryInIndex(OldGame* game, bool remove)
{
	std::string key = getIndexableKey(game, LANG_FILTER, false);
	if (key.empty() || key == UNKNOWN_LABEL)
		manageIndexEntry(&langIndexAllKeys, UNKNOWN_LABEL, remove, true);
	else
		for (const auto& val : Utils::String::split(key, ','))
			manageIndexEntry(&langIndexAllKeys, val, remove);
}

void FileFilterIndex::manageRegionEntryInIndex(OldGame* game, bool remove)
{
	std::string key = getIndexableKey(game, REGION_FILTER, false);
	if (key.empty() || key == UNKNOWN_LABEL)
		manageIndexEntry(&regionIndexAllKeys, UNKNOWN_LABEL, remove, true);
	else
		for (const auto& val : Utils::String::split(key, ','))
			manageIndexEntry(&regionIndexAllKeys, val, remove);
}

void FileFilterIndex::manageFamilyEntryInIndex(OldGame* game, bool remove)
{
	std::string key = getIndexableKey(game, FAMILY_FILTER, false);
	if (!key.empty() && key != UNKNOWN_LABEL)
		manageIndexEntry(&familyIndexAllKeys, key, remove);
}

void FileFilterIndex::manageGenreEntryInIndex(OldGame* game, bool remove)
{
	for (const auto& key : getGenreFiltersNames(game))
		manageIndexEntry(&genreIndexAllKeys, key, remove);
}

void FileFilterIndex::managePlayerEntryInIndex(OldGame* game, bool remove)
{
	if (remove || !playersIndexAllKeys.empty())
		return;

	for (int i = 1; i < 10; i++)
		playersIndexAllKeys.insert(std::pair<std::string, int>(std::to_string(i), 1));
}

void FileFilterIndex::managePubDevEntryInIndex(OldGame* game, bool remove)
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

void FileFilterIndex::manageYearEntryInIndex(OldGame* game, bool remove)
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

// FileFilterIndexShow.cpp
int FileFilterIndex::showFile(OldGame* game)
{
	// this shouldn't happen, but just in case let's get it out of the way
	if (!isFiltered())
		return 1;

	// if folder, needs further inspection - i.e. see if folder contains at least one element
	// that should be shown
	if (game->getType() == FOLDER)
	{
		std::vector<OldGame*> children = game->getChildren();
		// iterate through all of the children, until there's a match

		for (std::vector<OldGame*>::const_iterator it = children.cbegin(); it != children.cend(); ++it)
			if (showFile(*it))
				return 1;

		return 0;
	}

	int textScore = getTextScore(game);
	bool keepGoing = textScore > 0;

	bool hasFilter = false;
	for (auto& decl : mFilterDecl)
	{
		if (*(decl.second.filteredByRef))
		{
			hasFilter = true;
			break;
		}
	}

	if (hasFilter && !passesActiveFilters(game))
		return 0;

	if (hasFilter)
		keepGoing = true;

	if (keepGoing && !mTextFilter.empty())
		return textScore;

	if (mTextFilter.empty() && !hasFilter)
		return 1;   // it was 0: a collection that is only limited to some systems was empty

	return keepGoing ? 1 : 0;
}

// FileFilterIndexShowFilters.cpp
bool FileFilterIndex::passesActiveFilters(OldGame* game)
{
	for (auto& it : mFilterDecl)
	{
		FilterDataDecl& filterData = it.second;
		if (!(*(filterData.filteredByRef)))
			continue;

		bool filterValid = false;

		if (filterData.type == HASMEDIA_FILTER)
		{
			auto it = mFilterDecl.find(HASMEDIA_FILTER);
			if (it == mFilterDecl.cend())
				break;

			auto keys = it->second.currentFilteredKeys;
			if (keys == nullptr)
				break;

			for (const auto& it : *keys)
			{
				if (it == "FALSE" || it == "TRUE")   // Here for Retrocompatibility
				{
					if (game->hasAnyMedia() == (it == "TRUE"))
					{
						filterValid = true;
						break;
					}
				}
				else
				{
					if (game->medias.count(it))
					{
						filterValid = true;
						break;
					}
				}
			}
		}
		else if (filterData.type == MISSING_MEDIA_FILTER)
		{
			auto it = mFilterDecl.find(MISSING_MEDIA_FILTER);
			if (it == mFilterDecl.cend())
				break;

			auto keys = it->second.currentFilteredKeys;
			if (keys == nullptr)
				break;

			for (const auto& it : *keys)
			{
				if (!game->medias.count(it))
				{
					filterValid = true;
					break;
				}
			}
		}
		else if (filterData.type == GENRE_FILTER)
		{
			for (const auto& val : getGenreFiltersNames(game))
			{
				if (isKeyBeingFilteredBy(val, filterData.type))
				{
					filterValid = true;
					break;
				}
			}
		}
		else if (filterData.type == PLAYER_FILTER)
		{
			auto range = game->parsePlayersRange();

			if (range.first <= 0 && range.second > 0)
				filterValid = isKeyBeingFilteredBy(std::to_string(range.second), filterData.type);
			else if (range.second > 0)
			{
				auto it = mFilterDecl.find(PLAYER_FILTER);
				if (it != mFilterDecl.cend())
				{
					auto fltKeys = it->second.currentFilteredKeys;
					if (fltKeys != nullptr)
					{
						for (const auto& flt : *fltKeys)
						{
							int val = Utils::String::toInteger(flt);
							if (range.first <= val && val <= range.second)
							{
								filterValid = true;
								break;
							}
						}
					}
				}
			}
		}
		else
		{
			// try to find a match
			std::string key = getIndexableKey(game, filterData.type, false);

			if (filterData.type == LANG_FILTER || filterData.type == REGION_FILTER || filterData.type == TAG_FILTER)
			{
				for (const auto& val : Utils::String::split(key, ','))
					if (isKeyBeingFilteredBy(val, filterData.type))
						filterValid = true;
			}
			else
				filterValid = isKeyBeingFilteredBy(key, filterData.type);

			// if we didn't find a match, try for secondary keys - i.e. publisher and dev, or first genre
			if (!filterValid)
			{
				if (!filterData.hasSecondaryKey)
					return false;

				std::string secKey = getIndexableKey(game, filterData.type, true);
				if (secKey != UNKNOWN_LABEL)
					filterValid = isKeyBeingFilteredBy(secKey, filterData.type);
			}
		}

		// if still nothing, then it's not a match
		if (!filterValid)
			return false;
	}

	return true;
}

// FileFilterIndexShowText.cpp
// The rules are in Rust: rust/es-utils/src/search.rs.

void FileFilterIndex::setTextFilter(const std::string& text, bool useRelevancy)
{
	mTextFilter = text;
	mUseRelevency = useRelevancy;
}

int FileFilterIndex::getTextScore(OldGame* game)
{
	using Utils::RustText::view;

	if (mTextFilter.empty())
		return 0;

	const std::string name = game->name;
	if (mUseRelevency)
		return es_search_relevance(view(name), view(mTextFilter));

	return es_search_filter(view(name), view(mTextFilter), isChinese);
}

// CollectionFilter.cpp
// Creates an empty collection filter with the given display name.
// The filter is written immediately so the file exists before the gamelist
// starts adding games to it.
bool CollectionFilter::isFiltered()
{
	return mSystemFilter.size() > 0 || FileFilterIndex::isFiltered();
}

// A collection filter additionally restricts the game to the selected
// systems; the base filter handles text and metadata criteria first.
int CollectionFilter::showFile(OldGame* game)
{
	if (game == nullptr)
		return 0;

	if (mSystemFilter.size() > 0)
	{
		std::string system = game->system;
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

// CollectionFilterLoad.cpp
void CollectionFilter::load(const Utils::Xml::Node& root)
{
	clearAllFilters();

	for (Utils::Xml::Node node = root.firstChild(); node; node = node.next())
	{
		std::string name = node.name();

		if (name == "system")
			mSystemFilter.insert(node.text());
		else if (name == "text")
			mTextFilter = node.text();
		else if (name == "genre")
		{
			const int genre = es_genres_find(genreNames, Utils::RustText::view(node.text()));
			if (genres.count(genre))
				genreIndexFilteredKeys.insert(std::to_string(genre));
		}
		else if (name == "family")
			familyIndexFilteredKeys.insert(node.text());
		else if (name == "ratings")
			ratingsIndexFilteredKeys.insert(node.text());
		else if (name == "year")
			yearIndexFilteredKeys.insert(node.text());
		else if (name == "players")
			playersIndexFilteredKeys.insert(node.text());
		else if (name == "pubDev")
			pubDevIndexFilteredKeys.insert(node.text());
		else if (name == "favorites")
			favoritesIndexFilteredKeys.insert(node.text());
		else if (name == "kidGame")
			kidGameIndexFilteredKeys.insert(node.text());
		else if (name == "played")
			playedIndexFilteredKeys.insert(node.text());
		else if (name == "lang")
			langIndexFilteredKeys.insert(node.text());
		else if (name == "region")
			regionIndexFilteredKeys.insert(node.text());
		else if (name == "cheevos")
			cheevosIndexFilteredKeys.insert(node.text());
		else if (name == "vertical")
			verticalIndexFilteredKeys.insert(node.text());
		else if (name == "lightgun")
			lightGunIndexFilteredKeys.insert(node.text());
		else if (name == "wheel")
			wheelIndexFilteredKeys.insert(node.text());
		else if (name == "trackball")
			trackballIndexFilteredKeys.insert(node.text());
		else if (name == "spinner")
			spinnerIndexFilteredKeys.insert(node.text());
		else if (name == "downloaded")
			downloadedIndexFilteredKeys.insert(node.text());
		else if (name == "hasMedia")
			hasMediaIndexFilteredKeys.insert(node.text());
		else if (name == "missingMedia")
			missingMediaIndexFilteredKeys.insert(node.text());
		else if (name == "tag")
			tagIndexFilteredKeys.insert(node.text());
	}

	for (auto& it : mFilterDecl)
	{
		FilterDataDecl& filterData = it.second;
		*(filterData.filteredByRef) = (filterData.currentFilteredKeys->size() > 0);
	}
}

// CollectionFilterSave.cpp
void CollectionFilter::save(Utils::Xml::Node& root)
{
	for (const auto& key : mSystemFilter)
		root.appendChild("system").setText(key);

	if (!mTextFilter.empty())
		root.appendChild("text").setText(mTextFilter);

	for (const auto& key : genreIndexFilteredKeys)
	{
		auto genreName = genreStringFromIds({ key });
		if (!genreName.empty())
			root.appendChild("genre").setText(Utils::String::toUpper(genreName));
	}

	for (const auto& key : familyIndexFilteredKeys)
		root.appendChild("family").setText(key);

	for (const auto& key : playersIndexFilteredKeys)
		root.appendChild("players").setText(key);

	for (const auto& key : pubDevIndexFilteredKeys)
		root.appendChild("pubDev").setText(key);

	for (const auto& key : ratingsIndexFilteredKeys)
		root.appendChild("ratings").setText(key);

	for (const auto& key : yearIndexFilteredKeys)
		root.appendChild("year").setText(key);

	for (const auto& key : favoritesIndexFilteredKeys)
		root.appendChild("favorites").setText(key);

	for (const auto& key : kidGameIndexFilteredKeys)
		root.appendChild("kidGame").setText(key);

	for (const auto& key : playedIndexFilteredKeys)
		root.appendChild("played").setText(key);

	for (const auto& key : langIndexFilteredKeys)
		root.appendChild("lang").setText(key);

	for (const auto& key : regionIndexFilteredKeys)
		root.appendChild("region").setText(key);

	for (const auto& key : cheevosIndexFilteredKeys)
		root.appendChild("cheevos").setText(key);

	for (const auto& key : verticalIndexFilteredKeys)
		root.appendChild("vertical").setText(key);

	for (const auto& key : lightGunIndexFilteredKeys)
		root.appendChild("lightgun").setText(key);

	for (const auto& key : wheelIndexFilteredKeys)
		root.appendChild("wheel").setText(key);

	for (const auto& key : trackballIndexFilteredKeys)
		root.appendChild("trackball").setText(key);

	for (const auto& key : spinnerIndexFilteredKeys)
		root.appendChild("spinner").setText(key);

	for (const auto& key : downloadedIndexFilteredKeys)
		root.appendChild("downloaded").setText(key);

	for (const auto& key : hasMediaIndexFilteredKeys)
		root.appendChild("hasMedia").setText(key);

	for (const auto& key : missingMediaIndexFilteredKeys)
		root.appendChild("missingMedia").setText(key);

	for (const auto& key : tagIndexFilteredKeys)
		root.appendChild("tag").setText(key);
}
}   // namespace OldFilters
