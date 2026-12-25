// The values of each filter, and those that the user chose.
#include "FileFilterIndex.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::view;

void FileFilterIndex::setFilter(FilterIndexType type, const std::vector<std::string>* values)
{
	std::vector<EsText> texts;
	if (values != nullptr)
		for (const std::string& value : *values)
			texts.push_back(view(value));

	es_filters_choose(mFilters.get(), type, { texts.data(), texts.size() });
}

bool FileFilterIndex::isFilteredBy(FilterIndexType type) const
{
	return es_filters_is_active(mFilters.get(), type);
}

bool FileFilterIndex::isKeyBeingFilteredBy(const std::string& key, FilterIndexType type) const
{
	return es_filters_is_chosen(mFilters.get(), type, view(key));
}

std::vector<std::string> FileFilterIndex::getKnownValues(FilterIndexType type) const
{
	std::vector<std::string> values;
	es_filters_values(mFilters.get(), type, false, &values, Utils::RustText::addItem);
	return values;
}

std::vector<std::string> FileFilterIndex::getFilterValues(FilterIndexType type) const
{
	std::vector<std::string> values;
	es_filters_values(mFilters.get(), type, true, &values, Utils::RustText::addItem);
	return values;
}
