#pragma once
#ifndef ES_RUST_WINDOW_H
#define ES_RUST_WINDOW_H

// The part of es_rust.h for the window, its help and the power saver, see Window.h.

#include "es_rust_text.h"

extern "C"
{
	bool es_is_other_player(int32_t device, int32_t first);   // whether a pad is not the one of the first player, -1 if they have none

	enum EsShortcut : uint8_t
	{
		ES_SHORTCUT_NONE,
		ES_SHORTCUT_DONE,   // there is nothing more to do
		ES_SHORTCUT_FULL_SCREEN,
		ES_SHORTCUT_FRAME_RATE,
		ES_SHORTCUT_GRID,
		ES_SHORTCUT_TEXT,
		ES_SHORTCUT_IMAGE,
		ES_SHORTCUT_MOUSE
	};
	EsShortcut es_window_shortcut(int32_t key, bool isDown, bool hasAlt, bool hasControl);

	// The help at the bottom of the screen
	struct EsHelpPrompt
	{
		EsText button;
		EsText action;
	};
	struct EsHelpPrompts
	{
		const EsHelpPrompt* items;
		size_t count;
	};
	// Gives the place of each prompt to show, in their order, and its button. "ok" and "back" are those of the user
	void es_window_help(EsHelpPrompts prompts, EsText ok, EsText back, void* out, void (*add)(void* out, size_t place, EsText button));
	EsText es_help_picture(EsText button);   // empty if there is none
	EsText es_help_short(EsText text);       // the start of the text, for a narrow screen

	// The frames since the last time they were counted
	struct EsFrames
	{
		int32_t time;
		int32_t count;
		int32_t average;   // the time of a frame, when they were counted
	};
	bool es_frames_add(EsFrames* frames, int32_t time, EsFrames* counted);   // whether they were counted: "counted" is then written
	void es_frames_speed(const EsFrames* frames, void* out, EsAppend append);

	bool es_pointer_wait(int32_t* shown, int32_t time);   // whether the pointer of the mouse disappears

	EsText es_battery_picture(int32_t level, bool isCharging, const EsText* pictures);   // 6: while it charges, full, 75, 50, 25, empty

	// How long ES waits when nothing moves, in milliseconds. -1 for ever
	int32_t es_power_mode(EsText name);   // PowerSaver::mode
	struct EsScreensaverTimes
	{
		EsText behavior;
		int32_t time;
		int32_t videoTime;
		int32_t imageTime;
	};
	struct EsPowerTimeouts
	{
		int32_t start;   // before the screensaver
		int32_t next;    // while it is there
	};
	EsPowerTimeouts es_power_timeouts(int32_t mode, const EsScreensaverTimes* times);
}

#endif   // ES_RUST_WINDOW_H
