#pragma once
#ifndef ES_RUST_TEXT_TO_SPEECH_H
#define ES_RUST_TEXT_TO_SPEECH_H

// Part of es_rust.h: the screen reader (es-utils/src/text_to_speech.rs).

#include "es_rust_text.h"

extern "C"
{
	// The voice of espeak for a language of ES, like "fr_FR"; "default" when it has none
	EsText es_text_to_speech_voice(EsText language);
}

#endif   // ES_RUST_TEXT_TO_SPEECH_H
