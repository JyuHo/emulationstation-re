// The values of the menu come from the games of the list.
#include "FileFilterIndex.h"

#include "FileData.h"
#include "Genres.h"
#include "es_rust.h"
#include <utility>

void FileFilterIndex::addToIndex(FileData* game)
{
	game->detectLanguageAndRegion(false);
	es_filters_index(mFilters.get(), std::as_const(*game).getMetadata().fields(), Genres::names(), false);
}

void FileFilterIndex::removeFromIndex(FileData* game)
{
	es_filters_index(mFilters.get(), std::as_const(*game).getMetadata().fields(), Genres::names(), true);
}
