#pragma once
#ifndef ES_RUST_GAME_LIST_H
#define ES_RUST_GAME_LIST_H

// The part of es_rust.h for the lists of the games (es-utils/src/list_actions.rs): what the buttons, the themes and the
// help bar do.

#include "es_rust_text.h"

enum class EsGameListAction : uint8_t
{
	None,      // the input is for another component
	Nothing,   // the input is for the list, but it does nothing
	Back,
	Launch,
	Search,
	ListOptions,
	GameOptions,
	SaveStates,
	FilterFavorites,
	Random,
	Video,
	Manual,
	Map,
	Medias,
	Achievements,
	Favorite,
	NextSystem,
	PreviousSystem,
	NextLetter,
	PreviousLetter,
};

// Those that do another thing when they are held
enum class EsGameListButton : uint8_t
{
	Ok,
	Select,
	Y,
	X,
};

enum class EsPromptButton : uint8_t
{
	LeftRight,
	UpDown,
	Back,
	Ok,
	Select,
	X,
	Y,
};

enum class EsPromptText : uint8_t
{
	None,
	System,
	Choose,
	Back,
	SaveStatesHold,
	GameOptionsHold,
	Options,
	GameOptions,
	SaveStates,
	Favorite,
	Search,
	Random,
};

extern "C"
{
	struct EsGameListState
	{
		bool optionsAtNorth;   // the settings GameOptionsAtNorth, QuickSystemSelect and QuickJumpLetter
		bool quickSystem;
		bool quickLetter;
		bool isKid;
		bool hasSaves;    // the selected game can have saved states
		bool isOfGames;   // not the list of the tools
		bool isPopup;     // opened over another view
	};
	// The other buttons that are pressed. One can be several of them
	struct EsGameListKeys
	{
		bool isButton;   // one of EsGameListButton
		bool isReleased;
		bool l3;
		bool back;
		bool next;   // system
		bool previous;
		bool l2;
		bool r2;
	};
	struct EsGameListPrompt
	{
		EsPromptButton button;
		EsPromptText text;
		EsPromptText held;         // for the button when it is held
		EsGameListAction action;   // of a click
	};

	EsGameListAction es_game_list_named(EsText name);   // by a theme
	EsGameListAction es_game_list_pressed(const EsGameListState* state, EsGameListButton button);
	EsGameListAction es_game_list_held(const EsGameListState* state, EsGameListButton button);
	EsGameListAction es_game_list_moved(const EsGameListState* state, const EsGameListKeys* keys);
	// isLeft: the systems are changed with left and right
	void es_game_list_prompts(const EsGameListState* state, bool isWide, bool isLeft, void* out, void (*add)(void* out, const EsGameListPrompt* prompt));
}

#endif   // ES_RUST_GAME_LIST_H
