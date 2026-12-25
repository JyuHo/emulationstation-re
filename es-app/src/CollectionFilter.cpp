// The systems that a dynamic collection is limited to.
#include "FileFilterIndex.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::view;

bool CollectionFilter::isSystemSelected(const std::string& name) const
{
	return es_filters_has_system(mFilters.get(), view(name));
}

void CollectionFilter::setSystemSelected(const std::string& name, bool value)
{
	es_filters_choose_system(mFilters.get(), view(name), value);
}

void CollectionFilter::resetSystemFilter()
{
	es_filters_clear_systems(mFilters.get());
}
