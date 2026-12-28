#pragma once
#ifndef ES_RUST_GAME_PROCESSES_H
#define ES_RUST_GAME_PROCESSES_H

// The programs of a running game, found in /proc (es-utils/src/game_processes.rs). `proc`: an empty text for /proc, or
// the folder of a test.

#include "es_rust.h"

extern "C"
{
	struct EsProcesses
	{
		const int32_t* items;
		size_t count;
	};
	typedef void (*EsAddProcess)(void* out, int32_t id);

	void es_process_tree(EsText proc, int32_t root, void* out, EsAddProcess add);   // root and the programs below it
	// The programs, except `own`, whose command contains this text, and those that ES started with this number
	void es_processes_matching(EsText proc, int32_t own, EsText command, EsText launch, void* out, EsAddProcess add);
	void es_processes_of_game(EsText proc, EsProcesses programs, void* out, EsAddProcess add);   // without the shells around it
	bool es_process_is_running(EsText proc, int32_t id);   // false once it has ended, even if its parent does not know it yet
	void es_process_name(EsText proc, int32_t id, void* out, EsAppend append);
}

#endif   // ES_RUST_GAME_PROCESSES_H
