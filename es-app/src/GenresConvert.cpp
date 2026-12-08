// Conversion of a libretext genre to genre ids: the list is split on commas and slashes, the known
// names are mapped to their ids, and the result is stored in the GenreIds metadata. An unknown
// genre only logs, it does not clear an existing value.
#include "Genres.h"

#include "FileData.h"
#include "Log.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

bool Genres::genreExists(MetaDataList* file, int id)
{
	auto idToFind = std::to_string(id);

	for (const auto& id : getGenreFiltersNames(file))
		if (id == idToFind)
			return true;

	return false;
}

// A libretext genre can be "Action/Platformer" or a comma-separated list; each part is looked up as
// a full name, then the subgenre part alone when the full name is unknown. The ids are stored sorted
// so the same genre list always produces the same value.
void Genres::convertGenreToGenreIds(MetaDataList* file)
{
	auto genre = Utils::String::toUpper(file->get(MetaDataId::Genre));
	if (genre.empty())
		return;

	std::set<int> ids;

	auto g = mAllGenresNames.find(genre);
	if (g != mAllGenresNames.cend())
		ids.insert(g->second);
	else if (std::any_of(genre.cbegin(), genre.cend(), [](const char c)
	             { return c == ',' || c == '/'; }))
	{
		for (const auto& subgenre : Utils::String::splitAny(genre, ",", true))
		{
			auto sg = mAllGenresNames.find(Utils::String::trim(subgenre));
			if (sg != mAllGenresNames.cend())
				ids.insert(sg->second);
			else if (subgenre.find('/') != std::string::npos)
			{
				std::vector<std::string> subItems = Utils::String::splitAny(subgenre, "/", true);
				std::reverse(subItems.begin(), subItems.end());

				for (const auto& subitem : subItems)
				{
					auto sg = mAllGenresNames.find(Utils::String::trim(subitem));
					if (sg != mAllGenresNames.cend())
					{
						ids.insert(sg->second);
						break;
					}
				}
			}
		}
	}

	if (ids.size() > 0)
	{
		std::vector<std::string> list;
		list.reserve(ids.size());
		for (auto id : ids)
			list.push_back(std::to_string(id));

		file->set(MetaDataId::GenreIds, Utils::String::join(list, ","));
	}
	else
	{
		LOG(LogDebug) << "UNKNOWN GENRE : " << genre;
		// file->set(MetaDataId::GenreIds, "");
	}
}
