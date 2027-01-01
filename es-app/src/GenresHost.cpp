// The host that gives the loaded genres to the genre queries of Rust.
//
// Genres.cpp keeps the GameGenre objects and their map; Rust decides the parent links, the filter
// names, the readable names and the lookups.
#include "GenresRustHost.h"

#include "Genres.h"
#include "LocaleES.h"
#include "MetaData.h"
#include "es_rust_genre_query.h"
#include "utils/RustText.h"

#include <cstdint>
#include <string>

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}
}   // namespace

const EsGenresHost& GenresRustHost::host()
{
	static const EsGenresHost host = {
		nullptr,
		[](void*, void* game, void* out, EsAppend append)
		{
		    MetaDataList* data = static_cast<MetaDataList*>(game);
		    if (data != nullptr)
			    appendText(data->get(MetaDataId::GenreIds), out, append);
		},
		[](void*, int32_t id) -> void*
		{
		    auto found = Genres::mGenres.find(id);
		    return found != Genres::mGenres.cend() ? found->second : nullptr;
		},
		[](void*, void* genre) -> int32_t
		{
		    GameGenre* found = static_cast<GameGenre*>(genre);
		    return found != nullptr ? found->id : 0;
		},
		[](void*, void* genre) -> void*
		{
		    GameGenre* found = static_cast<GameGenre*>(genre);
		    return found != nullptr ? found->parent : nullptr;
		},
		[](void*, void* genre, int32_t language, void* out, EsAppend append)
		{
		    GameGenre* found = static_cast<GameGenre*>(genre);
		    if (found == nullptr || language < 0 || language >= 6)
			    return;

		    const std::string* names[6] = { &found->nom_en, &found->nom_fr, &found->nom_de, &found->nom_es, &found->nom_pt, &found->nom_ja };
		    appendText(*names[language], out, append);
		},
		[](void*, void* out, EsAppend append)
		{ appendText(EsLocale::language(), out, append); },
	};
	return host;
}
