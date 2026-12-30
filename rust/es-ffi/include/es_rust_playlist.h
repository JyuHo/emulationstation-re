#pragma once
#ifndef ES_RUST_PLAYLIST_H
#define ES_RUST_PLAYLIST_H

// Part of es_rust.h: the playlists of pictures and videos (es-utils/src/playlist.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsM3uPlaylist;
	struct EsM3uPlaylist* es_m3u_playlist_new(EsText file);
	void es_m3u_playlist_next(struct EsM3uPlaylist* playlist, void* out, EsAppend append);
	int32_t es_m3u_playlist_delay(const struct EsM3uPlaylist* playlist);
	bool es_m3u_playlist_rotate_on_show(const struct EsM3uPlaylist* playlist);
	void es_m3u_playlist_free(struct EsM3uPlaylist* playlist);

	struct EsGifPlaylist;
	struct EsGifPlaylist* es_gif_playlist_new(EsText file, int32_t totalFrames, int32_t delay);
	void es_gif_playlist_next(struct EsGifPlaylist* playlist, void* out, EsAppend append);
	int32_t es_gif_playlist_delay(const struct EsGifPlaylist* playlist);
	void es_gif_playlist_free(struct EsGifPlaylist* playlist);
}

#endif   // ES_RUST_PLAYLIST_H
