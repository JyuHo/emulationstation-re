#pragma once
#ifndef ES_RUST_BEZELS_H
#define ES_RUST_BEZELS_H

// The bezels of The Bezel Project (es-utils/src/bezel_project.rs).

#include "es_rust_downloads.h"
#include "es_rust_settings_page.h"

extern "C"
{
	struct EsBezelFolders
	{
		EsText own;     // the lists that the user wrote
		EsText cache;   // the last lists that were received
		EsText set;     // where the bezels go
		bool useCache;   // of the files that exist
	};

	struct EsBezelSystem
	{
		EsText name;
		EsText repository;
		bool isInstalled;
	};

	struct EsBezelGames
	{
		EsText folder;
		EsTexts extensions;   // with their point. None: all the files
	};

	// Receives a text to translate, then one that is not. They are only valid during the call
	struct EsBezelTell
	{
		void* out;
		void (*say)(void* out, EsRowLabel label, EsText text);
	};

	// Among the systems that ES has. If there is no list, `error` tells why
	void es_bezels_list(const EsWeb* web, const EsBezelFolders* folders, EsTexts known, void* out, void (*add)(void* out, const EsBezelSystem* system), const EsBezelTell* error);
	// Gives how many games have their own bezel, or -1 when `error` tells why it failed. `games`: null if ES does not have the system
	int32_t es_bezels_install(const EsWeb* web, const EsBezelFolders* folders, EsText name, const EsBezelGames* games, const EsBezelTell* report, const EsBezelTell* error);
	// False if some are left, or if `error` tells why it cannot
	bool es_bezels_remove(const EsWeb* web, const EsBezelFolders* folders, EsText name, const EsBezelTell* error);
}

#endif   // ES_RUST_BEZELS_H
