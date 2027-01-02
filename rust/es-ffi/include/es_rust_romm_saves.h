#pragma once
#ifndef ES_RUST_ROMM_SAVES_H
#define ES_RUST_ROMM_SAVES_H

#include "es_rust.h"
#include "es_rust_romm_server.h"

// The synchronization of the saves and of the saved states with RomM (es-utils, romm_save_sync.rs and romm_save_files.rs)
extern "C"
{
	// A game of this device that is on the server too
	struct EsRommSaveGame
	{
		int32_t number;   // on the server
		EsText path;
		EsText name;
		EsText system;
		EsText emulator;
		EsText core;
		const EsStateLayout* layouts;   // what es_savestates.cfg tells of the emulators of the system
		size_t layoutCount;
	};

	bool es_romm_saves_enabled(const EsRommHost* host);   // the player wants it, and the device is paired

	struct EsRommSaveOutcome
	{
		EsText message;     // what to tell the player
		EsText localDate;   // of the first conflict, or nothing if this device has no save
		EsText serverDate;
		int32_t conflicts;
	};
	// Waits for the end, and gives a Romm::SaveCheck
	uint8_t es_romm_saves_before_launch(const EsRommHost* host, const EsRommSaveGame* game, void* out, void (*set)(void* out, const EsRommSaveOutcome* outcome));
	bool es_romm_saves_resolve(const EsRommHost* host, const EsRommSaveGame* game, bool usesServer, void* message, EsAppend append);
	bool es_romm_saves_sync_all(const EsRommHost* host, void* message, EsAppend append);

	// In another thread, if none is already running
	void es_romm_saves_after_game(const EsRommHost* host, const EsRommSaveGame* game);
	void es_romm_saves_sync_all_in_background(const EsRommHost* host);
	void es_romm_saves_stop();   // waits for its end

	void es_romm_saves_status(void* out, EsAppend append);   // the end of the last one
	void es_romm_saves_mark_checked(EsText game);            // its next launch does not synchronize it again
	bool es_romm_saves_take_checked(EsText game);            // only once
}

#endif   // ES_RUST_ROMM_SAVES_H
