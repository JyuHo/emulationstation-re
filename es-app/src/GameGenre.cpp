// Localized name of a genre: the system language picks one of the translated names, falling back
// to English when the translation is empty.
#include "Genres.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>

std::string& GameGenre::getLocalizedName()
{
	static int locale = -1;

	if (locale < 0)
		locale = static_cast<int>(es_genre_locale(Utils::RustText::view(EsLocale::language())));

	const EsText names[6] = { Utils::RustText::view(nom_en), Utils::RustText::view(nom_fr), Utils::RustText::view(nom_de), Utils::RustText::view(nom_es), Utils::RustText::view(nom_pt), Utils::RustText::view(nom_ja) };
	switch (es_genre_pick(static_cast<uint32_t>(locale), { names, 6 }))
	{
	case 1:
		return nom_fr;
	case 2:
		return nom_de;
	case 3:
		return nom_es;
	case 4:
		return nom_pt;
	case 5:
		return nom_ja;
	default:
		return nom_en;
	}
}
