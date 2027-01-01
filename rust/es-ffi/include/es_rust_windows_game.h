#pragma once
#ifndef ES_RUST_WINDOWS_GAME_H
#define ES_RUST_WINDOWS_GAME_H

// The running game, on Windows (es-utils/src/windows_game.rs).

#include "es_rust.h"

struct EsGame;

extern "C"
{
	// Runs a line written for the shell, without a shell. `output` and `errors`: the files of its log, or empty texts.
	// Null, with the reason, when it cannot
	EsGame* es_game_start(EsText line, EsText output, EsText errors, bool waitsForAll, void* reason, EsAppend append);

	bool es_game_wait(EsGame* game, uint32_t milliseconds);   // true once it is over
	void es_game_close(EsGame* game);   // killed five seconds later if it is still there
	void es_game_pause(EsGame* game, bool isPaused);
	int32_t es_game_code(EsGame* game);
	bool es_game_is_in_front();   // the player is in the running game, not in ES nor in another program
	// what still runs goes on. Null does nothing
	void es_game_free(EsGame* game);
}

#endif   // ES_RUST_WINDOWS_GAME_H
