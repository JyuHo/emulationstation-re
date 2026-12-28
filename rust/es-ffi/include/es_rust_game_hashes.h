#pragma once
#ifndef ES_RUST_GAME_HASHES_H
#define ES_RUST_GAME_HASHES_H

// The CRC32 and the MD5 that tell which game a file is (es-utils/src/game_hashes.rs).

#include "es_rust_text.h"

extern "C"
{
	// Those of the only file of a .zip or .7z archive with `inArchive`, or nothing if the game cannot be read
	void es_game_crc32(EsText game, bool inArchive, void* out, EsAppend append);
	void es_game_md5(EsText game, bool inArchive, void* out, EsAppend append);

	// False without a hash, and for the one of an empty file: ES wrote it for the .7z archives that it could not read
	bool es_is_known_md5(EsText md5);

	void es_seven_zip(void* out, EsAppend append);   // the program of 7-Zip that is installed
}

#endif   // ES_RUST_GAME_HASHES_H
