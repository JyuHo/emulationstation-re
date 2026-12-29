#pragma once
#ifndef ES_RUST_ROM_FOLDERS_H
#define ES_RUST_ROM_FOLDERS_H

// The standard folders of the systems in the ROMs folder (es-utils/src/rom_folders.rs).

#include "es_rust_text.h"

extern "C"
{
	// Creates the missing folders of the list file (rom_folders.txt) under romsFolder; gives back the paths
	// that could not be created
	void es_rom_folders_create(EsText romsFolder, EsText listFile, void* out, EsAppend add);
}

#endif   // ES_RUST_ROM_FOLDERS_H
