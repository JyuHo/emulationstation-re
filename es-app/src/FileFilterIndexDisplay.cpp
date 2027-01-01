// The summary of the active filters, in the header of the list.
#include "FileFilterIndex.h"

#include "FileFilterIndexDisplayHost.h"

std::string FileFilterIndex::getDisplayLabel(bool includeText) const
{
	return filterDisplayLabel(mFilters.get(), includeText);
}
