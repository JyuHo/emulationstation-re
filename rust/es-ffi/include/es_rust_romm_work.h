#pragma once
#ifndef ES_RUST_ROMM_WORK_H
#define ES_RUST_ROMM_WORK_H

// The background workers of RomM and their work queue (es-utils, romm_work.rs).

#include "es_rust_text.h"

extern "C"
{
	// Number of parallel workers to use now, from CPU cores and load average (negative: unknown)
	int32_t es_romm_background_workers(int32_t cores, double load);
	// How many threads run a queue of count items; 0 when there is nothing to do
	int32_t es_romm_run_workers(size_t count, int32_t workers);
}

#endif   // ES_RUST_ROMM_WORK_H
