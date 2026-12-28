#pragma once
#ifndef ES_RUST_DISCS_H
#define ES_RUST_DISCS_H

// Part of es_rust.h: the files that come with a game on discs (es-utils/src/disc_files.rs).

#include "es_rust_text.h"

extern "C"
{
	bool es_disc_names_files(EsText extension);                                  // ".cue", ".m3u"... in small letters
	void es_disc_files(EsText game, EsText contents, void* out, EsAppend add);   // the path of each file that the one of the game names

	struct EsDiscGame
	{
		EsText path;
		EsText root;   // the folder of the system
		EsText home;
		EsText memory;   // what was remembered of its files, or nothing to read them again
		bool useCache;
	};

	// Gives the files of a game. True if they were read again: `memory` receives what to remember of them
	bool es_discs_look(const EsDiscGame* game, void* files, EsAppend add, void* memory, EsAppend append);
}

#endif   // ES_RUST_DISCS_H
