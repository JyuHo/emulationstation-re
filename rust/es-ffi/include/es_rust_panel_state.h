#pragma once
#ifndef ES_RUST_PANEL_STATE_H
#define ES_RUST_PANEL_STATE_H

// Part of es_rust.h: what the panel shown over a game does with the buttons, and what it says (es-utils/src/side_panel_state.rs).

#include "es_rust_panel_drawing.h"
#include "es_rust_settings_page.h"

extern "C"
{
	enum class EsPanelRow : uint8_t   // of the main page
	{
		Volume,
		SaveStates,
		Shortcuts,
		Quit,
		Resume,
	};
	enum class EsPanelPage : uint8_t
	{
		Main,
		SaveStates,
		Shortcuts,
	};
	enum class EsPanelKey : uint8_t
	{
		Up,
		Down,
		Left,
		Right,
		Accept,
		Delete,
		Back,
		QuitGame,   // hotkey and start
		Other,
	};
	enum class EsPanelEffect : uint8_t
	{
		Nothing,
		Volume,   // the value is the new one
		Quit,
		LoadState,   // the value is the place of the save
		DeleteState,
		CreateState,
		WaitForSave,   // the emulator makes the save itself. The value is 0 when the player gives up
	};
	struct EsPanelAnswer
	{
		EsPanelEffect effect;
		int32_t value;
		bool closes;
		bool isUsed;   // the button had a meaning
	};
	struct EsPanelOptions
	{
		bool hasVolume;
		bool hasSaves;
		bool canSave;      // ES can make a save
		bool canAskSave;   // the emulator can, with its own buttons
	};
	// C++ reads it, and only these functions change it
	struct EsPanel
	{
		EsPanelOptions options;
		int32_t volume;
		int32_t lastVolume;
		EsPanelPage page;
		int32_t row;
		int32_t saves;
		int32_t saveRow;
		int32_t firstSave;
		int32_t firstShortcut;
		int32_t seenShortcuts;
		bool isWaiting;    // for the save of the emulator
		bool isDeleting;   // the panel asks if the save is to be deleted
	};
	EsPanel es_panel_new(EsPanelOptions options, int32_t volume, int32_t saves);
	int32_t es_panel_place(const EsPanel* panel, EsPanelRow row);   // -1 if the row is not shown
	EsPanelAnswer es_panel_press(EsPanel* panel, EsPanelKey key);
	void es_panel_set_saves(EsPanel* panel, int32_t saves, bool hasSaves);
	void es_panel_saved(EsPanel* panel, int32_t saves, bool hasSaves);   // the emulator made its save

	static constexpr int32_t ES_PANEL_SEEN_SAVES = 6;
	static constexpr int32_t ES_PANEL_NEW_SAVE = -1;
	static constexpr int32_t ES_PANEL_NO_SAVE = -2;
	int32_t es_panel_seen_save(const EsPanel* panel, int32_t seen);   // the place of a save, or one of the two above

	struct EsPanelWords   // constants
	{
		EsRowLabel title;
		EsRowLabel hint;
		bool isWarning;
	};
	EsPanelWords es_panel_words(const EsPanel* panel);
	void es_panel_help(const EsPanel* panel, void* context, void (*add)(void* context, EsText button, EsRowLabel label));
	void es_panel_shortcuts(void* context, void (*add)(void* context, EsRowLabel label, EsTexts buttons));   // a picture, or the name of a button

	void es_panel_fill_content(const EsPanel* panel, EsPanelContent* content);   // all but the sizes and the memory
	void es_panel_follow_layout(EsPanel* panel, const EsPanelLayout* layout);
	void es_panel_fill_state(const EsPanel* panel, EsPanelState* state);   // all but the colors and the memory

	// The game under the panel stops once it has seen all the buttons released (es-utils/src/game_pause.rs)
	enum class EsPauseOrder : uint8_t
	{
		Nothing,
		Stop,
		Resume,
	};
	struct EsGamePause   // C++ only keeps it
	{
		bool isStopped;
		bool isFree;
		int32_t released;
		int32_t waited;
	};
	EsPauseOrder es_game_pause_follow(EsGamePause* pause, bool isWanted, bool isHeld, int32_t elapsed);   // in milliseconds
}

#endif   // ES_RUST_PANEL_STATE_H
