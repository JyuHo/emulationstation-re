#pragma once
#ifndef ES_RUST_TYPING_H
#define ES_RUST_TYPING_H

// Part of es_rust.h: the keyboard on the screen to type a text (es-utils/src/text_keyboard.rs).

#include "es_rust_component.h"
#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>

extern "C"
{
	constexpr int ES_TYPING_COLUMNS = 13;
	constexpr int ES_TYPING_ROWS = 5;

	enum class EsTypingKind : uint8_t
	{
		Letter,
		Space,
		Delete,
		Ok,
		Shift,
		Alt,
		Reset,
		Cancel,
	};
	struct EsTypingKey
	{
		EsTypingKind kind;
		struct
		{
			int32_t column;
			int32_t row;
			int32_t columns;   // how many it takes
			int32_t rows;
		} place;
		EsText label;   // now. In English for "reset" and "cancel"
	};
	size_t es_typing_init(EsComponent* component, EsText language, bool isMultiLine);   // how many keys it has
	EsTypingKey es_typing_key(EsComponent* component, size_t index);

	enum class EsTypingAction : uint8_t
	{
		Nothing,
		Write,
		Accept,
		Reset,
		Cancel,
	};
	struct EsTypingPressed
	{
		EsTypingAction action;
		EsText text;   // to write
	};
	// The labels may have changed after these two
	EsTypingPressed es_typing_press(EsComponent* component, size_t index);
	void es_typing_shift(EsComponent* component);
	bool es_typing_is_held(EsComponent* component, EsTypingKind kind);   // shift and alt stay pressed

	// Writes the size of the window, and returns the height of the text. "line": the height of a line
	float es_typing_size(EsComponent* component, const int32_t (*screen)[2], float line, bool isFullScreen, float (*size)[2]);
}

#endif   // ES_RUST_TYPING_H
