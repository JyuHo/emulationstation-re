// Localized name of a genre: the system language picks one of the translated names, falling back
// to English when the translation is empty. The choice and the cached language are in Rust.
#include "Genres.h"

#include "GenresRustHost.h"
#include "es_rust_genre_query.h"
#include "utils/RustText.h"

#include <string>

std::string& GameGenre::getLocalizedName()
{
	const EsText names[6] = { Utils::RustText::view(nom_en), Utils::RustText::view(nom_fr), Utils::RustText::view(nom_de), Utils::RustText::view(nom_es), Utils::RustText::view(nom_pt), Utils::RustText::view(nom_ja) };
	switch (es_genre_localized_index(&GenresRustHost::host(), names))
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
