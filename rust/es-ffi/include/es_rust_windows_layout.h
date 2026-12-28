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
}

#endif   // ES_RUST_WINDOWS_LAYOUT_H
