#pragma once
#ifndef ES_RUST_ROMM_SAVE_LOCAL_H
#define ES_RUST_ROMM_SAVE_LOCAL_H

// The local saves of RomM and the batches of their synchronization: es-utils/src/romm_saves.rs and state_config.rs.
// C++ keeps the files, the state configuration and the logs; Rust decides which files are kept, their hashes, the
// states of the game, the bank of the emulator and the eligibility of a job.

#include "es_rust_text.h"

extern "C"
{
	size_t es_romm_save_max_roms(void);
	size_t es_romm_save_batch_end(size_t total, size_t first);
	// Merges the conflicts of a chunk: 0 nothing, 1 the caller takes the conflict, 2 the count was added
	uint8_t es_romm_save_conflict_merge(int32_t* currentCount, int32_t nextCount);
	bool es_romm_save_can_prepare_source(bool isGame, bool hasSource, bool isRemote, int32_t romId);
	bool es_romm_save_layout_valid(bool hasSave, bool hasStates);
	bool es_romm_save_sync_enabled(bool syncSaves, bool usable);

	EsText es_romm_save_bank_core(EsText emulator, EsText core);
	EsText es_romm_save_bank_alias(EsText emulator, EsText core);
	EsText es_romm_save_emulator_of(EsText emulator, EsText bankCore);
	EsText es_romm_state_rom_name(bool noFileExtension, EsText path);

	struct EsRommSaveLocalFile
	{
		EsText path;
		bool isFolder;
		bool isFile;
		uint64_t size;
	};
	// Gives the files of a local save, sorted, to `add`
	void es_romm_save_local_files(bool isFolderSave, const EsRommSaveLocalFile* entries, size_t count, void* out, EsAppend add);
	// Gives RomM's hash of the files of a local save to `append`
	void es_romm_save_local_hash(EsText saveDir, EsText saveStem, bool isFolder, EsTexts files, void* out, EsAppend append);

	struct EsRommSaveStateEntry
	{
		EsText path;
		bool hidden;
		bool directory;
	};
	struct EsRommSaveStatePatterns
	{
		EsText directory;
		EsText image;
		EsText autoImage;
		EsText file;
		EsText autoFile;
		EsText romName;
	};
	struct EsRommSaveStateHost
	{
		void* context;
		// Writes the name of the rom to `out` through `append` and gives its slot
		bool (*matchSlot)(void* context, EsText fileName, int32_t* slot, void* out, EsAppend append);
		bool (*matchAuto)(void* context, EsText fileName, void* out, EsAppend append);
		uint64_t (*fileSize)(void* context, EsText path);
		bool (*exists)(void* context, EsText path);
	};
	struct EsRommLocalState
	{
		EsText slot;
		EsText path;
		EsText screenshot;
		EsText hash;
	};
	// Gives each state of the game to `add`, in the order of the folder
	void es_romm_save_local_states(const EsRommSaveStatePatterns* patterns, const EsRommSaveStateEntry* entries, size_t count,
	    const EsRommSaveStateHost* host, void* out, void (*add)(void* out, const EsRommLocalState* state));
}

#endif   // ES_RUST_ROMM_SAVE_LOCAL_H
