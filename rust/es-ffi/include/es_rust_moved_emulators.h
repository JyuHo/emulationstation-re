#pragma once
#ifndef ES_RUST_MOVED_EMULATORS_H
#define ES_RUST_MOVED_EMULATORS_H

// Only for the emulators of the catalog, when the folder of ES was moved. The code is in rust/es-ffi/src/system_config.rs

#include "es_rust_text.h"

extern "C"
{
	// Gives its new command to an emulator in the es_systems_*.cfg of "config". If it fails, "append" receives why
	bool es_systems_follow(EsText id, EsTexts command, EsText config, void* error, EsAppend append);
}

#endif   // ES_RUST_MOVED_EMULATORS_H
