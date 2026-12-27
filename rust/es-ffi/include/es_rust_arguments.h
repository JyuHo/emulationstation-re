#pragma once
#ifndef ES_RUST_ARGUMENTS_H
#define ES_RUST_ARGUMENTS_H

// Part of es_rust.h: the command line of ES (es-utils/src/arguments.rs).

#include "es_rust_text.h"

// What to do with an option
enum class EsArgumentTarget : uint8_t
{
	Bool,   // a setting, 1 or 0
	Int,
	Text,
	Video,
	VideoDuration,
	Demo,
	DemoFolder,
	ShowHiddenFiles,
	NoStartupGame,
};

enum class EsArgumentsOutcome : uint8_t
{
	Run,
	Wrong,
	Help,
};

extern "C"
{
	struct EsArgument
	{
		EsText name;   // of the setting, else empty
		EsText text;
		int32_t number;
		EsArgumentTarget target;
	};
	EsText es_arguments_home(EsTexts arguments);   // the folder after "--home", or an empty text
	// Without the name of the program. "error" takes what is wrong
	EsArgumentsOutcome es_arguments_read(EsTexts arguments, void* out, void (*change)(void* out, const EsArgument* argument), void* error, EsAppend append);
}

#endif   // ES_RUST_ARGUMENTS_H
