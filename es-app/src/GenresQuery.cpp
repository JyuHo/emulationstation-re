// Queries over the loaded genres: existence by id, the filter names of a game (a subgenre also
// adds its parent), the readable name of a genre list, and the lookup by name.
#include "Genres.h"

#include "FileData.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <string>
#include <vector>

bool Genres::genreExists(int id)
{
	return id > 0 && mGenres.find(id) != mGenres.cend();
}

std::vector<std::string> Genres::getGenreFiltersNames(MetaDataList* game)
{
	std::vector<std::string> ret;

	auto ids = Utils::String::split(game->get(MetaDataId::GenreIds), ',', true);
	for (const auto& id : ids)
	{
		auto g = mGenres.find(Utils::String::toInteger(id));
		if (g != mGenres.cend())
		{
			if (g->second->parent != nullptr)
			{
				ret.push_back(std::to_string(g->second->parent->id));
				ret.push_back(std::to_string(g->second->id));
			}
			else
				ret.push_back(std::to_string(g->second->id));
		}
	}

	return ret;
}

std::string Genres::genreStringFromIds(const std::vector<std::string>& ids, bool localized)
{
	std::vector<std::string> ret;

	for (const auto& id : ids)
	{
		auto g = mGenres.find(Utils::String::toInteger(id));
		if (g != mGenres.cend())
		{
			if (g->second->parent != nullptr)
			{
				if (localized)
					ret.push_back(g->second->parent->getLocalizedName() + " / " + g->second->getLocalizedName());
				else
					ret.push_back(g->second->parent->nom_en + " / " + g->second->nom_en);

				continue;
			}

			ret.push_back(localized ? g->second->getLocalizedName() : g->second->nom_en);
		}
	}

	return Utils::String::join(ret, ", ");
}

GameGenre* Genres::getGameGenre(const std::string& id)
{
	auto genre = mGenres.find(Utils::String::toInteger(id));
	if (genre != mGenres.cend())
		return genre->second;

	return nullptr;
}

GameGenre* Genres::fromGenreName(const std::string& name)
{
	auto g = mAllGenresNames.find(Utils::String::toUpper(name));
	if (g != mAllGenresNames.cend())
		return mGenres[g->second];

	if (name.find('/') != std::string::npos)
	{
		for (const auto& subgenre : Utils::String::splitAny(Utils::String::toUpper(name), "/", true))
		{
			auto sg = mAllGenresNames.find(Utils::String::trim(subgenre));
			if (sg != mAllGenresNames.cend())
				return mGenres[sg->second];
		}
	}

	return nullptr;
}
