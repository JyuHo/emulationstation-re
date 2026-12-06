// Copying and resetting filter indexes.
//
// importIndex() merges another index (used when a collection is created from
// a system) while copyFrom() replaces the current state. resetIndex() clears
// both the all-keys and filtered-keys maps before a rebuild.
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

	for (const auto& value : FileTag::Values())
		manageIndexEntry(&tagIndexAllKeys, value.Name, false);
}
