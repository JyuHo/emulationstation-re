#pragma once
#ifndef ES_RUST_SOUND_H
#define ES_RUST_SOUND_H

// The part of es_rust.h for the mix of the sounds, see audio/AudioMixer.h.

#include "es_rust_text.h"

extern "C"
{
	// The mix of the music and of the sounds. The samples go by pairs, left and right, at 48,000 Hz
	struct EsSamples
	{
		const float* items;
		size_t count;
	};

	// How loud the music is while it starts or stops
	struct EsFade
	{
		float gain;
		float step;     // 0 when the gain does not change
		bool is_last;   // whether the music ends once it is silent
	};

	EsFade es_sound_start(int32_t milliseconds);
	void es_sound_stop(EsFade* fade, int32_t milliseconds);
	bool es_sound_add_music(float* out, size_t count, EsSamples music, float volume, EsFade* fade);   // false once it has ended
	size_t es_sound_add(float* out, size_t count, EsSamples sound, size_t position);                  // gives the new position
	void es_sound_limit(float* out, size_t count);
	float es_sound_volume(int32_t setting);
}

#endif   // ES_RUST_SOUND_H
