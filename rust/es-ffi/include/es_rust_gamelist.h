#pragma once
#ifndef ES_RUST_GAMELIST_H
#define ES_RUST_GAMELIST_H

// Reads and writes the gamelist.xml of the systems (es-utils/src/gamelist_files.rs). ES keeps the games, and makes the ones
// that are new.

#include "es_rust.h"

class FileData;
struct EsXml;

extern "C"
{
	struct EsKnownFile
	{
		FileData* file;   // null if there is none
		bool isFolder;
	};

	struct EsFoundGame
	{
		const EsXml* document;
		uint32_t node;
		EsText path;   // the whole one
		bool isFolder;
		bool isRecovered;   // from a recovery file: the list of the system does not have it yet
	};

	enum EsGamelistSource : uint8_t
	{
		ES_GAMELIST_ALONE,   // the disk was not read: the list has all the games
		ES_GAMELIST_DISK,   // the disk was read, as far as `maxDepth` folders below the one of the system (0: no limit)
		ES_GAMELIST_REQUEST   // from another program, with games that are new
	};

	struct EsGameFiles
	{
		void* context;
		FileData* root;   // the folder of the system, and its path
		EsText folder;
		EsGamelistSource source;
		size_t maxDepth;
		EsKnownFile (*find)(void* context, EsText path);
		// The file is known by `key` from now on. Null if it is not a game: the BIOS of an arcade machine
		FileData* (*add)(void* context, FileData* folder, EsText path, EsText key, bool isFolder);
		bool (*hasExtension)(void* context, EsText extension);   // in lower case
		bool (*exists)(void* context, EsText path);
		void (*resolve)(void* context, EsText path, void* out, EsAppend append);   // the whole path of what a list has
		void (*load)(void* context, FileData* file, const EsFoundGame* found);   // the fields of a game
		void (*log)(void* context, bool isError, EsText line);
	};

	// Finds a game, or adds it with the folders that lead to it. Null if it has no place in the system
	FileData* es_game_place(const EsGameFiles* files, EsText path);

	struct EsGamelistGame
	{
		const EsMetadata* fields;
		EsText path;
		EsText canonical;   // the same one without . nor ..
		EsText name;   // the one that it has when the list gives none
		bool isFolder;
	};
	struct EsGamelistGames
	{
		const EsGamelistGame* items;
		size_t count;
	};
	struct EsGamelistHost
	{
		EsMetadataHost fields;
		void (*canonical)(EsText path, EsText folder, void* out, EsAppend append);   // of a path written in the list
		void (*log)(uint8_t level, EsText line);   // a LogLevel
		bool useCache;
	};
	struct EsGamelists
	{
		EsText name;   // of the system
		EsText folder;   // of its games, as es_systems.cfg gives it
		EsText root;   // the same one, as the tree of the games has it
		EsText data;   // the one of ES
		const EsGamelistHost* host;
	};

	// All of them write in the log what goes wrong. A size is the one of the list, that a recovery file keeps: it is only
	// read again with the same list
	uint64_t es_gamelists_read(const EsGamelists* lists, const EsGameFiles* files);
	void es_gamelists_receive(const EsGamelists* lists, EsText text, const EsGameFiles* files);   // from another program
	void es_gamelists_update(const EsGamelists* lists, EsGamelistGames changed);
	void es_gamelists_pack(const EsGamelists* lists);   // removes what has no file any more
	void es_gamelists_clean(const EsGamelists* lists, EsGamelistGames changed, EsGamelistGames games);   // the same, and the medias
	// False if there is nothing to write. With `isWhole`, the paths are not relative to the folder of the games
	bool es_gamelists_write_game(const EsGamelists* lists, const EsGamelistGame* game, EsText path, uint64_t size, bool isWhole);
	bool es_gamelists_keep_game(const EsGamelists* lists, const EsGamelistGame* game, uint64_t size);   // its recovery file
	bool es_gamelists_forget_game(const EsGamelists* lists, EsText path);   // false if it has none
	bool es_gamelist_media_is_cached(EsText current, EsText cacheRoot);   // a media of a game of RomM
}

#endif   // ES_RUST_GAMELIST_H
