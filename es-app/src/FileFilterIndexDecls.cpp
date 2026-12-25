// The names of the filters in the menu.
#include "FileFilterIndex.h"

#include "LocaleES.h"
#include "es_rust.h"
#include <map>

std::vector<FilterDataDecl> FileFilterIndex::getFilterDataDecls()
{
	const std::map<int, std::string> labels = {
		{ FAVORITES_FILTER, _("FAVORITES") },
		{ GENRE_FILTER, _("GENRE") },
		{ TAG_FILTER, _("TAG") },
		{ FAMILY_FILTER, _("FAMILY") },
		{ PLAYER_FILTER, _("PLAYERS") },
		{ PUBDEV_FILTER, _("PUBLISHER/DEVELOPER") },
		{ RATINGS_FILTER, _("RATING") },
		{ YEAR_FILTER, _("YEAR") },
		{ LANG_FILTER, _("LANGUAGE") },
		{ REGION_FILTER, _("REGION") },
		{ KIDGAME_FILTER, _("KIDGAME") },
		{ PLAYED_FILTER, _("ALREADY PLAYED") },
		{ CHEEVOS_FILTER, _("HAS ACHIEVEMENTS") },
		{ VERTICAL_FILTER, _("VERTICAL") },
		{ LIGHTGUN_FILTER, _("LIGHTGUN") },
		{ WHEEL_FILTER, _("STEERING WHEEL") },
		{ TRACKBALL_FILTER, _("TRACKBALL") },
		{ SPINNER_FILTER, _("SPINNER") },
		{ ROMM_FILTER, _("DOWNLOADED") },
		{ HASMEDIA_FILTER, _("HAVING MEDIAS") },
		{ MISSING_MEDIA_FILTER, _("MISSING MEDIAS") }
	};

	std::vector<FilterDataDecl> decls;
	int32_t type = 0;
	for (size_t i = 0; es_filter_at(i, &type); i++)
		decls.push_back({ static_cast<FilterIndexType>(type), labels.at(type) });
	return decls;
}
