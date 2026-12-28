#pragma once
#ifndef ES_RUST_WINDOWS_INPUT_H
#define ES_RUST_WINDOWS_INPUT_H

// The keys and the mouse that ES gives to a game, on Windows (es-utils/src/windows_input.rs).

#include <cstdint>

extern "C"
{
	// The codes are those of InputCodes.h. False when Windows refuses them: the game has more rights than ES
	bool es_input_key(int32_t code, bool isPressed);
	bool es_input_button(int32_t code, bool isPressed);
	bool es_input_move(int32_t x, int32_t y);   // in pixels, from where the mouse is
}

#endif   // ES_RUST_WINDOWS_INPUT_H
