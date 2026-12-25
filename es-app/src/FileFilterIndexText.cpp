// The search by name.
#include "FileFilterIndex.h"

#include "es_rust.h"
#include "utils/RustText.h"

void FileFilterIndex::setTextFilter(const std::string& text, bool useRelevancy)
{
	es_filters_set_text(mFilters.get(), Utils::RustText::view(text), useRelevancy);
}

std::string FileFilterIndex::getTextFilter() const
{
	return Utils::RustText::text(es_filters_text(mFilters.get()));
}

bool FileFilterIndex::hasRelevency() const
{
	return es_filters_is_by_relevance(mFilters.get());
}
