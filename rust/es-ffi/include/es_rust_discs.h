#pragma once
#ifndef ES_RUST_DISCS_H
#define ES_RUST_DISCS_H

// Part of es_rust.h: the files that come with a game on discs (es-utils/src/disc_files.rs).

#include "es_rust_text.h"

extern "C"
{
	bool es_disc_names_files(EsText extension);                                  // ".cue", ".m3u"... in small letters
	void es_disc_files(EsText game, EsText contents, void* out, EsAppend add);   // each name, as it is written in the file of the game
}

#endif   // ES_RUST_DISCS_H
