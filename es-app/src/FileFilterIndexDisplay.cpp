// The summary of the active filters, in the header of the list.
#include "FileFilterIndex.h"

#include "Genres.h"
#include "LocaleES.h"
#include "es_rust_filter_menu.h"

std::string FileFilterIndex::getDisplayLabel(bool includeText) const
{
	std::string filterInfo;
	const std::string text = getTextFilter();
	if (includeText && !text.empty())
		filterInfo = _("SEARCH") + " : " + text;

	for (const FilterDataDecl& decl : getFilterDataDecls(EsFilterMode::Full))
	{
		if (!isFilteredBy(decl.type))
			continue;

		std::string items;
		for (const std::string& item : getFilterValues(decl.type))
		{
			if (item.empty())
				continue;

			GameGenre* genre = decl.type == GENRE_FILTER ? Genres::getGameGenre(item) : nullptr;
			items += (items.empty() ? "" : ", ") + (genre != nullptr ? genre->getLocalizedName() : item);
		}

		if (!items.empty())
			filterInfo += (filterInfo.empty() ? "" : ", ") + decl.menuLabel + " : " + items;
	}

	return filterInfo;
}
