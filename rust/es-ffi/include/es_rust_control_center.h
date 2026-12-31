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

	// The debounce of the hotkey chord, the axis that is held and the save state features of the panel
	struct EsControlCenterPoll
	{
		int32_t pressed_polls;
		bool ignore_until_release;
	};
	struct EsControlCenterPollResult
	{
		bool opens;
		EsControlCenterPoll state;
	};
	EsControlCenterPollResult es_control_center_poll(bool pressed, const EsControlCenterPoll* state);
	int32_t es_control_center_pressed_polls(int32_t count, bool pressed);   // for HotkeyExitWatcher
	bool es_control_center_axis_held(int16_t value, int16_t rest);
	struct EsControlCenterSaveStates
	{
		bool available;
		bool creatable;
		bool via_hotkey;
	};
	EsControlCenterSaveStates es_control_center_save_states(EsText emulator, bool has_save_button, bool repository_enabled);
	bool es_control_center_state_listed(int32_t slot, bool slotValid, EsText configEmulator, bool configActive);
	bool es_control_center_is_auto_slot(int32_t slot);
	bool es_control_center_melonds_slot_valid(int32_t slot);
	bool es_control_center_exit_poll(bool pressed, int32_t* polls);   // updates the poll count
	bool es_control_center_refresh_due(int32_t* timer, int32_t delta);   // reads the memory every second

}

#endif   // ES_RUST_CONTROL_CENTER_H
