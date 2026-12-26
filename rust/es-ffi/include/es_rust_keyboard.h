#pragma once
#ifndef ES_RUST_KEYBOARD_H
#define ES_RUST_KEYBOARD_H

// Part of es_rust.h: the keyboard on the screen (es-utils/src/screen_keyboard.rs).

#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>

enum class EsKeyboardMove : uint8_t
{
	Left,
	Right,
	Up,
	Down,
};

extern "C"
{
	struct EsKeyPlace
	{
		size_t x;
		size_t y;
	};
	EsKeyPlace es_keyboard_find(EsText name);   // the first key if this one is not on the keyboard
	EsText es_keyboard_key(EsKeyPlace place);
	EsKeyPlace es_keyboard_move(EsKeyPlace place, EsKeyboardMove direction);
	// The picture with the colors of the keys: "active" are those the button had, seen until some are taken
	void es_keyboard_paint(EsText svg, EsTexts active, EsTexts taken, EsKeyPlace current, void* out, EsAppend append);
}

#endif   // ES_RUST_KEYBOARD_H
