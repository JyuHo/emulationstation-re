#pragma once

// The host that gives the SaveState objects, the repository and the files to the save state rules
// of Rust (rust/es-utils/src/save_state.rs). SaveStateRustHost is a friend of SaveState.

#include "es_rust_text.h"

struct EsSaveStateHost;

struct SaveStateRustHost
{
	static const EsSaveStateHost& host();

	static bool hasConfig(void* context, void* state);
	static bool configIncremental(void* context, void* state);
	static bool configIsActive(void* context, void* state, void* game);
	static void configEmulator(void* context, void* state, void* out, EsAppend append);
	static void configCore(void* context, void* state, void* out, EsAppend append);
	static int32_t slot(void* context, void* state);
	static bool raCommands(void* context, void* state);
	static void fileName(void* context, void* state, void* out, EsAppend append);
	static void screenshot(void* context, void* state, void* out, EsAppend append);
	static void newSlotFile(void* context, void* state, void* out, EsAppend append);
	static void newSlotChecksum(void* context, void* state, void* out, EsAppend append);
	static void autoFileBackup(void* context, void* state, void* out, EsAppend append);
	static void autoImageBackup(void* context, void* state, void* out, EsAppend append);
	static void setNewSlotFile(void* context, void* state, EsText path);
	static void setNewSlotChecksum(void* context, void* state, EsText checksum);
	static void setAutoFileBackup(void* context, void* state, EsText path);
	static void setAutoImageBackup(void* context, void* state, EsText path);

	static bool repositorySupportsIncremental(void* context, void* game);
	static int32_t nextFreeSlot(void* context, void* state, void* game);
	static bool increments(void* context);
	static bool usesCurrentSlot(void* context);
	static void renumberSlots(void* context, void* game, void* state);
	static void stateFilename(void* context, void* state, int32_t slot, bool fullPath, bool image, void* out, EsAppend append);
	static bool exists(void* context, EsText path);
	static void removeFile(void* context, EsText path);
	static void renameFile(void* context, EsText from, EsText to);
	static bool copyFile(void* context, EsText from, EsText to);
	static void md5(void* context, EsText path, void* out, EsAppend append);
};
