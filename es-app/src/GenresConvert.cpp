// Conversion of a libretext genre to genre ids: the list is split on commas and slashes, the known
// names are mapped to their ids, and the result is stored in the GenreIds metadata. An unknown
// genre only logs, it does not clear an existing value.
#include "Genres.h"

#include "FileData.h"
#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <string>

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
	const std::string genre = file->get(MetaDataId::Genre);
	if (genre.empty())
		return;

	std::string ids;
	es_genres_find_all(mNames, Utils::RustText::view(genre), &ids, Utils::RustText::append);
	if (ids.empty())
		LOG(LogDebug) << "UNKNOWN GENRE : " << genre;
	else
		file->set(MetaDataId::GenreIds, ids);
}
