#pragma once
#ifndef ES_RUST_GAMES_FOLDER_H
#define ES_RUST_GAMES_FOLDER_H

// The folder of the games, that the player can choose (es-utils/src/games_folder.rs). The files of ES write it ~/ROMs, or
// ./ROMs in the collections, even then.

#include "es_rust_text.h"

extern "C"
{
	struct EsGamePlaces
	{
		EsText home;
		EsText chosen;   // in the place of ROMs, or an empty text
		EsText usual;    // the usual folder of the games (home/ROMs, or library/roms on Windows portable)
	};
	// Gives the path of a folder of es_systems.cfg
	void es_games_folder(const EsGamePlaces* places, EsText written, void* out, EsAppend append);

	// The path of a game of a collection, and what a collection writes for a game. False if the choice changes nothing
	bool es_collection_game(const EsGamePlaces* places, EsText written, void* out, EsAppend append);
	bool es_collection_written(const EsGamePlaces* places, EsText game, void* out, EsAppend append);
	// Gives the fresh content of a collection, with the games of the old one that are lost: their disk can be absent
	void es_collection_keep_lost(EsText old, EsText fresh, void* context, bool (*isLost)(void* context, EsText written), void* out, EsAppend append);

	bool es_folder_has_something(EsText folder);
	// Gives the disks of Windows, as "C:". Nothing on Linux
	void es_drives(void* out, EsAppend add);
}

#endif   // ES_RUST_GAMES_FOLDER_H
