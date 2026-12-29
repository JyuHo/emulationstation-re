#pragma once
#ifndef ES_RUST_CONTROL_CENTER_H
#define ES_RUST_CONTROL_CENTER_H

// What the panel shown over a game asks from the desktop (es-utils/src/desktop_sound.rs, screenshot.rs) and from the
// emulators (panel_states.rs).

#include "es_rust.h"

extern "C"
{
	// The mixer of the desktop: the game has the sound device
	enum EsMixer : uint8_t
	{
		ES_MIXER_NONE,
		ES_MIXER_PIPEWIRE,
		ES_MIXER_PULSEAUDIO,
		ES_MIXER_ALSA
	};
	EsMixer es_mixer_find();
	int32_t es_mixer_volume(EsMixer mixer);   // in percents
	void es_mixer_set_volume(EsMixer mixer, int32_t volume);

	// Writes a picture of the whole screen with the first tool that can. `display`: $DISPLAY, or an empty text
	bool es_screenshot(EsText file, bool isWayland, EsText display, int32_t width, int32_t height);

	void es_melonds_state(EsText saves, EsText system, EsText game, int32_t slot, void* out, EsAppend append);   // gives a path, or nothing if there is no such slot
	int32_t es_melonds_free_slot(const int32_t* used, size_t count);   // or 0
	bool es_emulator_saves_with_hotkey(EsText emulator);   // hotkey + Y, that the player presses
	bool es_azahar_make_newest(EsText file, uint64_t now);   // for its shortcut, that loads the newest state. False if it is not one
}

#endif   // ES_RUST_CONTROL_CENTER_H
