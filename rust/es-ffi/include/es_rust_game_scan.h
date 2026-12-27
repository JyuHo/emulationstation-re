#pragma once
#ifndef ES_RUST_GAME_SCAN_H
#define ES_RUST_GAME_SCAN_H

// Reads the folder of the games of a system (es-utils/src/game_scan.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsScanRules
	{
		EsText system;
		size_t maxDepth;   // 0: no limit
		bool showsHidden;
		bool readsMedias;   // the folders of medias too, so that the disk answers faster later
		bool useCache;
	};

	struct EsScanHost
	{
		void* context;
		bool (*isGame)(void* context, EsText path, EsText extension);   // the extension is in lower case
		// `parent`: 0 for the folder of the system, or the number of the folder in what was given, from 1
		void (*add)(void* context, EsText path, size_t parent, bool isFolder);
	};

	// Gives the games of a folder and of the ones below, with these folders: each one comes before what is in it
	void es_game_scan(EsText folder, const EsScanRules* rules, const EsScanHost* host);
}

#endif   // ES_RUST_GAME_SCAN_H
