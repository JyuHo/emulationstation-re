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
	// The window and its tiles (es-utils/src/state_tiles.rs)
	struct EsStatePiece
	{
		EsText text;
		bool isTranslated;
	};
	typedef void (*EsStateSay)(void* context, EsStatePiece piece);
	void es_state_tile_title(EsStateTileKind kind, int32_t slot, void* context, EsStateSay say);
	void es_state_tile_picture(EsText screenshot, EsText game, void* out, EsAppend append);

	struct EsStateWindowLayout
	{
		float col0;
		float col2;
		float row0;
		float row1;
		float row2;
		float row4;
	};
	struct EsStateWindowInputs
	{
		float sizeHeight;
		float screenHeight;
		float originY;
		bool hasTitle;
		float titleHeight;
		bool showHelp;
		float helpY;
		float helpLetterHeight;
	};
	EsStateWindowLayout es_state_window_layout(const EsStateWindowInputs* input);
	struct EsStateCenterAnimation
	{
		float width;
		float height;
		float fromX;
		float fromY;
		float toX;
		float toY;
	};
	EsStateCenterAnimation es_state_center_animation(float screenWidth, float screenHeight);

	enum class EsStateAction : uint8_t
	{
		None,
		Close,
		Launch,
		Delete,
		Copy,
	};
	EsStateAction es_state_input_action(bool isDown, bool backOrL3, bool ok, bool y, bool x);
	bool es_state_copy_slot(int32_t nextFree, int32_t firstSlot, bool hasConfig, int32_t* slot);
	bool es_state_has_file(bool hasTile, bool hasFileName);
	bool es_state_is_incremental(bool canIncrement, bool hasConfig, bool configIncremental, bool repositoryIncremental);
	bool es_state_has_auto_save(bool repositorySupports, bool settingIsOne);

}

#endif   // ES_RUST_STATE_TILES_H
