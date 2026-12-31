#pragma once
#ifndef ES_RUST_GAME_PADS_H
#define ES_RUST_GAME_PADS_H

// The pads while a game runs (es-utils/src/game_pads.rs), and the keys that they give to an emulator (pad_to_key.rs).

#include "es_rust.h"

extern "C"
{
	struct EsGamePad
	{
		EsText path;   // of its device, if it is known
		EsText guid;
	};
	struct EsGamePads
	{
		const EsGamePad* items;
		size_t count;
	};
	// The place of a pad of ES among those that are connected, or -1. `place`: where ES saw it, or -1
	int32_t es_game_pad_find(const EsGamePad* pad, int32_t place, EsGamePads connected, bool inAnyPlace);

	// `kind` is the one of InputBinding::Type. `state`: 1 for a button, the directions of a hat, the place of an axis
	bool es_game_pad_is_pressed(int32_t kind, int32_t value, int32_t state);

	struct EsPadKeys;

	enum EsPadEventKind : uint8_t
	{
		ES_PAD_KEY,   // x: its code for Linux, y: 1 when it is pressed
		ES_PAD_MOUSE_BUTTON,
		ES_PAD_MOUSE_MOVE   // x and y: in pixels
	};
	struct EsPadEvent
	{
		EsPadEventKind kind;
		int32_t x;
		int32_t y;
	};
	typedef int32_t (*EsPadState)(void* context, size_t pad, int32_t kind, int32_t id);
	typedef void (*EsSendPadEvent)(void* context, const EsPadEvent* event);

	EsPadKeys* es_pad_keys_new();
	void es_pad_keys_close(EsPadKeys* keys);
	bool es_pad_keys_add(EsPadKeys* keys, EsKeyMappings mappings, EsPadInputs inputs);   // false if there is nothing to do: the pad is not added
	bool es_pad_keys_used(const EsPadKeys* keys, void* out, void (*add)(void* out, int32_t code));   // gives the keys. True if the mouse is used too
	size_t es_pad_keys_count(const EsPadKeys* keys, size_t* sticks);   // the actions, and the sticks that move the mouse
	void es_pad_keys_poll(EsPadKeys* keys, void* context, EsPadState state, EsSendPadEvent send);
	void es_pad_keys_stop(EsPadKeys* keys, void* context, EsSendPadEvent send);   // releases what is held
	bool es_pad_keys_enabled(bool hasKeyboard, bool hasMouse, bool hasPads);
}

#endif   // ES_RUST_GAME_PADS_H
