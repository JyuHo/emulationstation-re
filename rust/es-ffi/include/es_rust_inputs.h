#pragma once
#ifndef ES_RUST_INPUTS_H
#define ES_RUST_INPUTS_H

// The part of es_rust.h for the configuration of the pads, see InputConfig.h and MultiStateInput.h.

#include "es_rust_text.h"

extern "C"
{
	// How to look for the configuration of a pad, see es_pad_file_read
	enum EsPadSearch : uint8_t
	{
		ES_PAD_EXACT,         // the same name and GUID, or the same GUID without the checksum of SDL
		ES_PAD_APPROXIMATE,   // the same GUID, or else the same name
		ES_PAD_BATOCERA       // the same GUID without checksum, with the same name if possible
	};

	EsText es_input_stick(EsText direction, bool* isReversed);   // the direction of the left stick that does the same, or an empty text

	enum EsButtonSign : uint8_t
	{
		ES_BUTTON_LABEL,
		ES_BUTTON_PLACE,
		ES_BUTTON_PICTURE
	};
	EsText es_button_sign(EsText button, EsButtonSign sign, bool isASouth);   // a text of ES, or "button"

	// A button that does one thing when it is pressed, and another one when it is held
	struct EsHeldButton
	{
		int32_t time;
		bool isPressed;
	};
	bool es_held_button_input(EsHeldButton* button, bool isButton, bool isDown);   // whether it was pressed and released before it was held
	bool es_held_button_wait(EsHeldButton* button, int32_t time);                  // whether it is now held
}

#endif   // ES_RUST_INPUTS_H
