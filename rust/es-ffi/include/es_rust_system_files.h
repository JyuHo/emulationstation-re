#pragma once
#ifndef ES_RUST_SYSTEM_FILES_H
#define ES_RUST_SYSTEM_FILES_H

// The files that describe the systems and their options, and what is needed to show a system (es-utils/src/system_files.rs).

#include "es_rust_games_folder.h"
#include "es_rust_text.h"

extern "C"
{
	// Gives the files of these folders that add to the main one: es_systems_*.cfg for the prefix "es_systems_"
	void es_system_additions(EsTexts folders, EsText prefix, bool useCache, void* out, EsAppend add);

	struct EsDescribedSystem
	{
		EsText name;
		EsText folder;   // as es_systems.cfg writes it
		EsText command;
		bool hasExtensions;
	};
	enum EsSystemVerdict : uint8_t
	{
		ES_SYSTEM_LOAD,
		ES_SYSTEM_MAKE_FOLDER,   // its folder has to be made first
		ES_SYSTEM_INCOMPLETE,   // it has no name, extension, folder or command
		ES_SYSTEM_NO_FOLDER   // its folder is not there, and is not where ES can make it: a disk can be missing
	};
	// Gives the folder of the games, and says whether the system can be shown. `needsFolder`: a system
	// without games is left out, and this one has none on a server
	EsSystemVerdict es_system_check(const EsDescribedSystem* system, const EsGamePlaces* places, bool needsFolder, bool useCache, void* folder, EsAppend append);
}

#endif   // ES_RUST_SYSTEM_FILES_H
