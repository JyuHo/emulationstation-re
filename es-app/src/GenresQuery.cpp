// Queries over the loaded genres: existence by id, the filter names of a game (a subgenre also
// adds its parent), the readable name of a genre list, and the lookup by name.
#include "Genres.h"

#include "FileData.h"
#include "GenresRustHost.h"
#include "es_rust_genre_query.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <string>
#include <vector>

bool Genres::genreExists(int id)
{
	return es_genre_exists(&GenresRustHost::host(), id);
}

std::vector<std::string> Genres::getGenreFiltersNames(MetaDataList* game)
{
	std::vector<std::string> ret;
	es_genres_filters_names(&GenresRustHost::host(), game, &ret, Utils::RustText::addItem);
	return ret;
}

std::string Genres::genreStringFromIds(const std::vector<std::string>& ids, bool localized)
{
	const std::vector<EsText> views = Utils::RustText::views(ids);
	std::string ret;
	es_genre_string_from_ids(&GenresRustHost::host(), { views.data(), views.size() }, localized, &ret, Utils::RustText::append);
	return ret;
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
	return static_cast<GameGenre*>(es_genre_from_name(mNames, &GenresRustHost::host(), Utils::RustText::view(name)));
}
