#pragma once
#ifndef ES_RUST_ROMM_LIBRARY_H
#define ES_RUST_ROMM_LIBRARY_H

#include "es_rust_romm_server.h"

// The synchronization of the library of RomM, in the background (es-utils, romm_library.rs)
extern "C"
{
	void es_romm_library_start(const EsRommHost* host);     // at the start of ES: if a server is paired
	bool es_romm_library_request(const EsRommHost* host);   // false if it is already being done
	void es_romm_library_cancel();                          // it stops a little later
	void es_romm_library_stop();                            // waits for its end
	bool es_romm_library_is_running();
	void es_romm_library_status(void* out, EsAppend append);   // to show to the player

	void es_romm_set_game_running(bool isRunning);   // the work in the background waits meanwhile
}

#endif   // ES_RUST_ROMM_LIBRARY_H
