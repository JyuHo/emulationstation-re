#pragma once
#ifndef ES_RUST_GAMELIST_LOAD_H
#define ES_RUST_GAMELIST_LOAD_H

// Reads the games of a gamelist.xml (es-utils/src/gamelist_load.rs). ES keeps them, and makes the ones that are new.

#include "es_rust_text.h"

class FileData;
struct EsXml;

extern "C"
{
	struct EsKnownFile
	{
		FileData* file;   // null if there is none
		bool isFolder;
	};

	struct EsGameFiles
	{
		void* context;
		FileData* root;   // the folder of the system, and its path
		EsText folder;
		EsKnownFile (*find)(void* context, EsText path);
		// The file is known by `key` from now on. Null if it is not a game: the BIOS of an arcade machine
		FileData* (*add)(void* context, FileData* folder, EsText path, EsText key, bool isFolder);
		bool (*hasExtension)(void* context, EsText extension);   // in lower case
		bool (*exists)(void* context, EsText path);
		void (*resolve)(void* context, EsText path, void* out, EsAppend append);   // the whole path of what a list has
		void (*load)(void* context, FileData* file, uint32_t node, EsText path, bool isFolder);   // the fields of a game
		void (*log)(void* context, bool isError, EsText line);
	};

	enum EsGamelistSource : uint8_t
	{
		ES_GAMELIST_ALONE,   // the disk was not read: the list has all the games
		ES_GAMELIST_DISK,   // the disk was read, as far as `maxDepth` folders below the one of the system (0: no limit)
		ES_GAMELIST_REQUEST   // from another program, with games that are new
	};

	// Finds a game, or adds it with the folders that lead to it. Null if it has no place in the system
	FileData* es_game_place(const EsGameFiles* files, EsText path);
	void es_gamelist_load(const EsXml* document, uint32_t list, EsGamelistSource source, size_t maxDepth, const EsGameFiles* files);
}

#endif   // ES_RUST_GAMELIST_LOAD_H
