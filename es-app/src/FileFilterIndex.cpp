// The filters of a list of games are in Rust: rust/es-utils/src/game_filters.rs
#include "FileFilterIndex.h"
#include "es_rust.h"

FileFilterIndex::FileFilterIndex()
    : mFilters(es_filters_new(), es_filters_close)
{
	resetIndex();
}

bool FileFilterIndex::isFiltered() const
{
	return es_filters_is_filtered(mFilters.get());
}

void FileFilterIndex::importIndex(const FileFilterIndex* indexToImport)
{
	es_filters_import(mFilters.get(), indexToImport->mFilters.get());
}

void FileFilterIndex::copyFrom(const FileFilterIndex* indexToImport)
{
	es_filters_copy(mFilters.get(), indexToImport->mFilters.get());
}
