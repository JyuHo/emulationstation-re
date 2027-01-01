#pragma once
#ifndef ES_RUST_GENRE_QUERY_H
#define ES_RUST_GENRE_QUERY_H

// The queries over the genres of games and the links of Genres::init (es-utils/src/genre_query.rs).
// C++ keeps the GameGenre objects and their map; the callbacks below give them to Rust and perform
// the links and the mutations. Handles are opaque to Rust and are passed back unchanged. A null
// handle is turned into an empty text, no lookup or no mutation rather than being dereferenced.

#include "es_rust_text.h"

extern "C"
{
	struct EsGenres;

	// What the queries need from the loaded genres. The texts are only valid during the call that gives
	// them; `append` copies them before returning. A callback keeps no pointer after the call.
	struct EsGenresHost
	{
		void* context;   // given back to every callback

		// MetaDataList::get(MetaDataId::GenreIds) of the game. A null game gives nothing.
		void (*genreIds)(void* context, void* game, void* out, EsAppend append);
		// The genre of the map with this id, or null.
		void* (*findGenre)(void* context, int32_t id);
		// GameGenre::id and GameGenre::parent. Null genre: 0 and null.
		int32_t (*genreId)(void* context, void* genre);
		void* (*genreParent)(void* context, void* genre);
		// One of the names of the genre: language 0 English, 1 French, 2 German, 3 Spanish, 4 Portuguese,
		// 5 Japanese. Anything else gives nothing.
		void (*genreNames)(void* context, void* genre, int32_t language, void* out, EsAppend append);
		// The language of ES (EsLocale::language()). Only called once, the first time a localized name is
		// needed, as the static locale of GameGenre::getLocalizedName was.
		void (*language)(void* context, void* out, EsAppend append);
	};

	typedef void (*EsGenreLink)(void* out, size_t child, size_t parent, bool addChild);

	// The parent links that Genres::init gives the genres: for each linked genre, the index of the child,
	// the index of the parent in the file, and whether the parent takes it in its children. The callbacks
	// only give valid indexes in the list of the genres of the file.
	void es_genres_links(const EsGenres* genres, void* out, EsGenreLink link);

	// Genres::getGenreFiltersNames: each id of the game, with the id of its parent before it. Each id is
	// given to `append` (RustText::addItem for a vector of strings).
	void es_genres_filters_names(const EsGenresHost* host, void* game, void* out, EsAppend append);

	// Genres::genreExists(int): only a positive id is looked up.
	bool es_genre_exists(const EsGenresHost* host, int32_t id);

	// Genres::genreExists(MetaDataList*, int).
	bool es_genre_exists_for_game(const EsGenresHost* host, void* game, int32_t id);

	// Genres::genreStringFromIds: the readable names joined by ", ", a child as "Parent / Child".
	void es_genre_string_from_ids(const EsGenresHost* host, EsTexts ids, bool localized, void* out, EsAppend append);

	// Genres::fromGenreName. Null when the name or its genre is unknown. The map is asked even for the id 0
	// that an unknown name gives, as the old code did.
	void* es_genre_from_name(const EsGenres* genres, const EsGenresHost* host, EsText name);

	// GameGenre::getLocalizedName: the index of the name to return among the six names in the order English,
	// French, German, Spanish, Portuguese and Japanese. The language is read once and kept.
	uint32_t es_genre_localized_index(const EsGenresHost* host, const EsText* names);
}

#endif   // ES_RUST_GENRE_QUERY_H
