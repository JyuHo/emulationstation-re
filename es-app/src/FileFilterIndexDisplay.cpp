// Human-readable summary of the active filters, used by the gamelist header.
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

std::string FileFilterIndex::getDisplayLabel(bool includeText)
{
	std::string filterInfo;

	if (includeText && !mTextFilter.empty())
		filterInfo = _("SEARCH") + " : " + mTextFilter;

	for (const auto& decl : getFilterDataDecls())
	{
		auto items = getFilter(decl.type);
		if (items != nullptr && items->size())
		{
			std::string itemsString;
			for (const auto& item : (*items))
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
