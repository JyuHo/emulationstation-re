#pragma once
#ifndef ES_RUST_PAD_FILES_H
#define ES_RUST_PAD_FILES_H

// The files es_input.cfg, that say what the buttons of the pads are for (es-utils/src/pad_files.rs), see
// InputConfigLoad.h.

#include "es_rust.h"
#include "es_rust_inputs.h"

extern "C"
{
	struct EsNamedInput
	{
		EsText name;
		EsInput input;
	};
	struct EsNamedInputs
	{
		const EsNamedInput* items;
		size_t count;
	};
	// A pad, and what its inputs are for
	struct EsPad
	{
		EsText kind;   // "joystick", "keyboard" or "cec"
		EsText guid;
		EsText name;
		EsNamedInputs inputs;
	};
	struct EsPads
	{
		const EsPad* items;
		size_t count;
	};

	// Receives what was found for a pad
	struct EsPadReader
	{
		void* out;
		void (*found)(void* out, EsText guid, EsText name);   // called first: the pad in the file
		void (*add)(void* out, EsText name, EsInput input);
		void (*warn)(void* out, bool isDamaged, EsText text);
		bool (*convert)(void* out, EsInput* input);           // only for the file of Batocera. False to leave the input out
	};
	bool es_pad_file_read(EsText file, EsText guid, EsText name, EsPadSearch search, const EsPadReader* reader);

	// Puts a pad in a file. `append` receives what is wrong in the file, whose copy was made, or why it cannot be written
	bool es_pad_file_save(EsText file, const EsPad* pad, void* error, EsAppend append);
	bool es_pad_file_write(EsText file, EsPads pads);   // these pads only

	struct EsPadDevice
	{
		int32_t index;
		int32_t buttons;
		int32_t hats;
		int32_t axes;
	};
	// The arguments that describe the pad of a player (from 1) to the launcher
	void es_pad_arguments(int32_t player, EsText guid, EsText name, EsPadDevice device, void* out, EsAppend append);
}

#endif   // ES_RUST_PAD_FILES_H
