#pragma once
#ifndef ES_RUST_SAVE_STATE_H
#define ES_RUST_SAVE_STATE_H

// The decisions of SaveState::setupSaveState, SaveState::onGameEnded and SaveState::copyToSlot
// (es-utils/src/save_state.rs). C++ keeps the SaveState objects, the repository, the configuration
// and the files; Rust decides what to do and asks the callbacks below. Handles are opaque to Rust
// and are passed back unchanged. A null state or game gives empty values, false or no call rather
// than being dereferenced. The texts are only valid during the call and `append` copies them.

#include "es_rust_text.h"

extern "C"
{
	struct EsSaveStateHost
	{
		void* context;   // given back to every callback

		// SaveState and its configuration
		bool (*hasConfig)(void* context, void* state);   // config != nullptr
		bool (*configIncremental)(void* context, void* state);
		bool (*configIsActive)(void* context, void* state, void* game);   // SaveStateConfig::isActiveConfig(game)
		void (*configEmulator)(void* context, void* state, void* out, EsAppend append);
		void (*configCore)(void* context, void* state, void* out, EsAppend append);
		int32_t (*slot)(void* context, void* state);
		bool (*raCommands)(void* context, void* state);   // racommands
		void (*fileName)(void* context, void* state, void* out, EsAppend append);
		void (*screenshot)(void* context, void* state, void* out, EsAppend append);   // getScreenShot()
		void (*newSlotFile)(void* context, void* state, void* out, EsAppend append);
		void (*newSlotChecksum)(void* context, void* state, void* out, EsAppend append);
		void (*autoFileBackup)(void* context, void* state, void* out, EsAppend append);
		void (*autoImageBackup)(void* context, void* state, void* out, EsAppend append);
		void (*setNewSlotFile)(void* context, void* state, EsText path);
		void (*setNewSlotChecksum)(void* context, void* state, EsText checksum);
		void (*setAutoFileBackup)(void* context, void* state, EsText path);
		void (*setAutoImageBackup)(void* context, void* state, EsText path);

		// Repository and settings
		bool (*repositorySupportsIncremental)(void* context, void* game);
		int32_t (*nextFreeSlot)(void* context, void* state, void* game);   // SaveStateRepository::getNextFreeSlot
		bool (*increments)(void* context);                                 // SystemConf::getIncrementalSaveStates()
		bool (*usesCurrentSlot)(void* context);                            // SystemConf::getIncrementalSaveStatesUseCurrentSlot()
		void (*renumberSlots)(void* context, void* game, void* state);
		void (*stateFilename)(void* context, void* state, int32_t slot, bool fullPath, bool image, void* out, EsAppend append);

		// Files and checksum. `md5` is ApiSystem::getMD5(path, false).
		bool (*exists)(void* context, EsText path);
		void (*removeFile)(void* context, EsText path);
		void (*renameFile)(void* context, EsText from, EsText to);
		bool (*copyFile)(void* context, EsText from, EsText to);
		void (*md5)(void* context, EsText path, void* out, EsAppend append);
	};

	// setupSaveState: gives the command with the options of the state. A null game returns the command
	// unchanged without calling the host.
	void es_save_state_setup(const EsSaveStateHost* host, void* state, void* game, EsText command, void* out, EsAppend append);

	// onGameEnded: checks the backup files and renumbers the states of an incremental configuration.
	void es_save_state_ended(const EsSaveStateHost* host, void* state, void* game);

	// copyToSlot: copies or moves the state and its screenshot. False for a negative slot or a missing state.
	bool es_save_state_copy_to_slot(const EsSaveStateHost* host, void* state, int32_t slot, bool move);
}

#endif   // ES_RUST_SAVE_STATE_H
