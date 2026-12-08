// Active-filter evaluation.
//
// passesActiveFilters() walks the declaration table and short-circuits on the
// first filter that rejects the game. Media filters compare the metadata
// paths, player filters use the parsed player range, and all other filters
// compare against the normalized index keys.
#include "FileFilterIndex.h"

float jw_distance(std::string s1, std::string s2, bool caseSensitive = true);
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

bool FileFilterIndex::passesActiveFilters(FileData* game)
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
					std::string path = game->getMetadata().get(it);
					if (!path.empty() && Utils::FileSystem::exists(path))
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
				std::string path = game->getMetadata().get(it);
				if (path.empty() || !Utils::FileSystem::exists(path))
				{
					filterValid = true;
					break;
				}
			}
		}
		else if (filterData.type == GENRE_FILTER)
		{
			for (const auto& val : Genres::getGenreFiltersNames(&game->getMetadata()))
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
