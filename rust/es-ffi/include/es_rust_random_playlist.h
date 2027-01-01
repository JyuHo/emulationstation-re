#pragma once
#ifndef ES_RUST_RANDOM_PLAYLIST_H
#define ES_RUST_RANDOM_PLAYLIST_H

// The cache of the random property of a system (es-utils/src/random_playlist.rs).

#include "es_rust_text.h"

extern "C"
{
	bool es_random_playlist_cache_needs(EsText cached);     // true when the property still has to be computed
	EsText es_random_playlist_cache_store(EsText item);     // the item, or the mark of an empty playlist
	EsText es_random_playlist_cache_value(EsText cached);   // empty for the mark of an empty playlist
}

#endif   // ES_RUST_RANDOM_PLAYLIST_H
