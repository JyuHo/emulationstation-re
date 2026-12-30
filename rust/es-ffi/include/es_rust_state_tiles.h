#pragma once
#ifndef ES_RUST_STATE_TILES_H
#define ES_RUST_STATE_TILES_H

// Part of es_rust.h: the window of the save states of a game (es-utils/src/state_tiles.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsSaveState
	{
		int64_t date;   // in seconds
		int32_t slot;   // -1 for the one that the emulator makes when it closes
		int32_t emulator;     // 0 for the one that is used, then one number for each of the others
		bool isIncremental;   // each save goes to a new slot
	};
	struct EsSaveStates
	{
		const EsSaveState* items;
		size_t count;
	};
	enum class EsStateTileKind : uint8_t
	{
		NewGame,
		NewAutoSave,
		AutoSave,   // these three have a state
		Dated,
		Slot,
	};
	struct EsStateTile
	{
		EsStateTileKind kind;
		size_t place;   // of the state
	};
	void es_state_tiles(EsSaveStates states, bool hasAutoSave, void* context, void (*add)(void* context, EsStateTile tile));
	void es_state_tile_emulator(EsText emulator, EsText core, void* out, EsAppend append);

	// 0 for the emulator that is used, then one number for each other layout, in the order they are met
	struct EsStateEmulators;
	EsStateEmulators* es_state_emulators_new();
	void es_state_emulators_close(EsStateEmulators* numbers);
	int32_t es_state_emulator_number(EsStateEmulators* numbers, EsText directory, EsText emulator, EsText core, EsText file, bool isActive);
	struct EsStateGridTheme
	{
		int32_t slots;
		float screenWidth;
		float screenHeight;
		float fontSize;
		EsText fontPath;
		uint32_t selectorColor;
		uint32_t textColor;
		uint32_t selectedColor;
	};
	void es_state_grid_theme(const EsStateGridTheme* theme, void* out, EsAppend append);
}

#endif   // ES_RUST_STATE_TILES_H
