#pragma once
#ifndef ES_RUST_WINDOWS_LAYOUT_H
#define ES_RUST_WINDOWS_LAYOUT_H

// Moving the folders of the former flat Windows layout (es-utils/src/windows_layout.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsMoveCounts
	{
		uint64_t moved;
		uint64_t kept;
		uint64_t failed;
	};
	// Moves what source holds into destination, never overwriting a file that is already there
	EsMoveCounts es_windows_layout_merge(EsText source, EsText destination);

	// The data in library and the media in media, under the home folder
	bool es_windows_layout_is_portable(EsText home, EsText data, EsText media);

	// The fixed folders to move, in order, with the name shown to the user
	typedef void (*EsWindowsLayoutMoveAdd)(void* out, EsText shown, EsText source, EsText destination);
	void es_windows_layout_fixed_moves(EsText home, EsText library, EsText media, EsText cores, void* out, EsWindowsLayoutMoveAdd add);

	// An entry of the former emulators folder, unless it stays there ("standalone" or "cores")
	typedef void (*EsWindowsLayoutEmulatorMoveAdd)(void* out, EsText shown, EsText destination);
	void es_windows_layout_emulator_move(EsText name, EsText standalone, void* out, EsWindowsLayoutEmulatorMoveAdd add);

	// The log line of a move; false and nothing appended when no entry moved, was kept or failed
	bool es_windows_layout_move_log(EsText home, EsText shown, EsText destination, uint64_t moved, uint64_t kept, uint64_t failed, void* out, EsAppend append);

	// The settings and the paths they resolve to. The callbacks copy the texts during the call
	struct EsWindowsLayoutDefaultsHost
	{
		void* context;
		void (*get)(void* context, EsText setting, void* out, EsAppend append);
		void (*resolve)(void* context, EsText written, void* out, EsAppend append);
		void (*set)(void* context, EsText setting, EsText value);
		void (*save)(void* context);
	};
	typedef void (*EsWindowsLayoutLogAdd)(void* out, EsText line);
	// Clears the folder settings that still point to the former flat default; `add` gets each line to log
	void es_windows_layout_forget_defaults(const EsWindowsLayoutDefaultsHost* host, EsText home, void* out, EsWindowsLayoutLogAdd add);
}

#endif   // ES_RUST_WINDOWS_LAYOUT_H
