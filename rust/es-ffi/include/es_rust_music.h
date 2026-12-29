#pragma once
#ifndef ES_RUST_MUSIC_H
#define ES_RUST_MUSIC_H

// The background music: how loud it is, and the next song (es-utils/src/music.rs), see AudioManager.h.

#include "es_rust.h"

extern "C"
{
	struct EsMusic;                              // the songs to choose from, and the last ones played
	typedef int32_t (*EsRandom)(int32_t count);  // a number below `count`

	int32_t es_music_volume(int32_t setting);    // the volume of the mixer, from 0 to 128, for the one of the settings
	// The volume after some milliseconds: it goes down while a video plays. False when it stays the same
	bool es_music_next_volume(float* volume, int32_t loudest, bool is_video, int32_t milliseconds);

	EsMusic* es_music_new();
	void es_music_free(EsMusic* music);
	// Looks for the songs of a folder: all of them, or only those of a system. False if there is none
	bool es_music_find(EsMusic* music, EsText folder, const EsText* system, bool use_cache);
	bool es_music_choose(const EsMusic* music, EsRandom random, void* out, EsAppend append);   // not one played recently
	bool es_music_drop(EsMusic* music, EsText song);                      // it cannot be played. False if it was the only one
	void es_music_remember(EsMusic* music, EsText song, size_t count);    // it plays, among `count` songs, or 0: those found
}

#endif   // ES_RUST_MUSIC_H
