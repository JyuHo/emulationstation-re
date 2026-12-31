#pragma once
#ifndef ES_RUST_MAIN_WINDOW_H
#define ES_RUST_MAIN_WINDOW_H

// Part of es_rust.h: the main window and its loop (es-utils/src/main_window.rs), and what it draws for the light guns
// (es-utils/src/light_guns.rs).

#include "es_rust_window.h"

extern "C"
{
	// What the time and the user change in the window, in milliseconds
	struct EsRest
	{
		uint32_t idle;   // since the last input
		int32_t clock;   // before the clock is written again
		bool isSleeping;
		bool isNextShort;   // the next update does not count the time that ES spent to load something
	};
	int32_t es_rest_advance(EsRest* rest, int32_t time, int32_t average);   // the time that goes by for what is in the window
	bool es_rest_clock_is_late(EsRest* rest, int32_t time);
	bool es_rest_is_long(const EsRest* rest, uint32_t limit);   // for the screensaver, 0 without one
	bool es_rest_falls_asleep(EsRest* rest, uint32_t limit, bool isAllowed);
	bool es_rest_wakes(EsRest* rest);   // the user did something. Whether ES was sleeping

	// The pages of the window, the last one is over the others
	struct EsPage
	{
		bool isPopup;   // a message, or another small page that leaves the one below visible
		bool isLoading;
	};
	struct EsPages
	{
		const EsPage* items;
		size_t count;
	};
	enum class EsLayer : uint8_t
	{
		Page,
		Shade,     // of the theme, over the first page
		Blur,      // what is below a small page, if the user wants it
		NoShade,   // its picture can go
	};
	// What to draw, from the bottom. hasPicture: the shade keeps a picture of the first page
	void es_window_layers(EsPages pages, bool hasPicture, void* out, void (*add)(void* out, EsLayer layer, size_t page));
	size_t es_window_first_over_game(EsPages pages);

	// What the developer sees with F9
	struct EsStatistics
	{
		float fontMemory;   // in megabytes
		float textureMemory;
		float cachedMemory;
		float knownMemory;
		size_t maxMemory;
		int32_t queued;
		uint64_t draws;
		uint64_t quads;
		uint64_t singleDraws;
		uint64_t indexedDraws;
	};
	void es_window_statistics(const EsFrames* frames, const EsStatistics* now, void* out, EsAppend append);

	// The loop
	struct EsPowerSaver
	{
		int32_t mode;   // the time without any event before ES waits
		int32_t timeout;
	};
	struct EsWait
	{
		int32_t time;   // 0: it does not wait, -1: until there is an event
		bool isStandby;   // it is the power saver that waits
	};
	// screensaver: before it changes, 0 or less if it does not. saver: null when it is off. still: since the last event
	EsWait es_loop_wait(int32_t screensaver, const EsPowerSaver* saver, int32_t still);
	int32_t es_loop_pause(int32_t limit, bool isDrawn, int32_t spent);   // after a frame that took "spent". limit: frames by second, or 0
	bool es_main_prefer_x11(bool hasVideoDriver, bool hasEsWayland, bool controlCenter, EsText desktop, EsText session);   // KDE Wayland
	bool es_video_should_stop(int32_t total, int32_t duration);   // duration in tenths of a second

	// The light guns
	uint32_t es_gun_aim_color(size_t gun, size_t count, bool isPressed);
	struct EsGunBorderStyle
	{
		EsText mode;
		EsText size;
		EsText color;
		EsText ratio;
	};
	struct EsGunBorders
	{
		int32_t outer[4][4];   // x, y, width and height of each bar, in black
		int32_t inner[4][4];
		uint32_t color;
		int32_t margin[2];   // what is left of the screen on each side
	};
	bool es_gun_borders(const EsGunBorderStyle* style, bool isNeeded, const int32_t (*screen)[2], EsGunBorders* borders);
}

#endif   // ES_RUST_MAIN_WINDOW_H
