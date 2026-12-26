#pragma once
#ifndef ES_RUST_TYPING_H
#define ES_RUST_TYPING_H

// Part of es_rust.h: the keyboard on the screen to type a text (es-utils/src/text_keyboard.rs), and the field where it
// is typed (es-utils/src/text_field.rs).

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

	// The field. "line": the height of a line. "color": the one of the text
	void es_field_init(EsComponent* component, float line, uint32_t color);
	struct EsFieldText
	{
		EsText text;   // until it changes
		size_t cursor;
	};
	EsFieldText es_field_text(EsComponent* component);
	void es_field_set_text(EsComponent* component, EsText text);
	void es_field_set_cursor(EsComponent* component, size_t cursor);
	void es_field_type(EsComponent* component, EsText typed);   // at the cursor, if the text is edited

	enum class EsFieldKey : uint8_t
	{
		Other,
		Return,
		Escape,
		Home,
		End,
		Delete,
	};
	struct EsFieldPress
	{
		bool isKeyboard;
		bool isDown;
		bool isOk;         // the button that accepts
		bool isVertical;   // up or down
		int8_t side;       // -1 for the left, 1 for the right
		EsFieldKey key;    // of a keyboard
	};
	enum class EsFieldEditing : uint8_t
	{
		Same,
		Start,
		Stop,
	};
	enum class EsFieldChange : uint8_t
	{
		Nothing,
		Cursor,
		Text,
		Erase,   // the cursor is after the character that Delete erases: type "\b" once the text has followed
	};
	struct EsFieldReply
	{
		bool isUsed;
		EsFieldEditing editing;   // to do
		EsFieldChange change;     // done
	};
	EsFieldReply es_field_press(EsComponent* component, EsFieldPress press);

	void es_field_focus(EsComponent* component, bool isFocused);
	void es_field_edit(EsComponent* component, bool isEditing, bool isWaiting);   // waiting for the keys to be released
	bool es_field_is_editing(EsComponent* component);
	bool es_field_is_waiting(EsComponent* component);
	bool es_field_repeat(EsComponent* component);   // moves the cursor once if a key is held for long enough: call it until it does not

	float es_field_wrap(EsComponent* component);   // the width of the text if it can have several lines, or else 0
	// Where the cursor is in the text. If it is followed, the text moves to show it
	void es_field_set_place(EsComponent* component, const float (*place)[2], bool isFollowed);
}

#endif   // ES_RUST_TYPING_H
