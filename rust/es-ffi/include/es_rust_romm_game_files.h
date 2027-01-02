#pragma once
#ifndef ES_RUST_ROMM_GAME_FILES_H
#define ES_RUST_ROMM_GAME_FILES_H

#include "es_rust_romm_server.h"

// The games and the BIOS files of RomM (es-utils, romm_game_files.rs and romm_bios_files.rs)
extern "C"
{
	// Waits for the end. False with what to tell the player. The percentage is -1 when it is not known, or -2 while a
	// package is installed. cancel can be null
	bool es_romm_game_download(const EsRommHost* host, EsText path, const std::atomic<bool>* cancel, void* follower, void (*follow)(void* follower, int32_t percent, int64_t bytes), void* out, EsAppend append);
	void es_romm_game_downloaded(const EsRommHost* host, EsText path);   // keeps that it comes from RomM
	// Moves the medias of a game from the cache to its system. saveAs gives their names, and keep puts them in its metadata.
	// media is a Romm::Media, or -1 for the image of the game
	void es_romm_game_place_medias(const EsRommHost* host, EsText path, void* game, void (*saveAs)(void* game, int32_t media, EsText extension, void* out, EsAppend append), void (*keep)(void* game, int32_t media, EsText file));
	void es_romm_game_before_removal(const EsRommHost* host, EsText path);   // removes the files that ES does not find
	bool es_romm_game_after_removal(const EsRommHost* host, EsText path);    // true if the game is offered again

	struct EsRommBiosOutcome
	{
		int32_t downloaded;
		int32_t unavailable;
		int32_t failed;
	};
	// The ones that miss for a system, or for all of them if it is empty. hasReport: batocera-systems can tell them
	EsRommBiosOutcome es_romm_bios_download_missing(const EsRommHost* host, EsText system, bool hasReport, void* follower, void (*follow)(void* follower, EsText file));
	EsRommBiosOutcome es_romm_bios_download_all(const EsRommHost* host, void* follower, void (*follow)(void* follower, EsText file));
	size_t es_romm_bios_count(const EsRommHost* host);   // on the server
	bool es_romm_bios_must_check(const EsRommHost* host, EsText game, EsText system, bool isOn, bool hasReport);   // before the game starts
	void es_romm_bios_checked(EsText game);                                                                        // not again at its next launch
}

#endif   // ES_RUST_ROMM_GAME_FILES_H
