#pragma once
#ifndef ES_RUST_WINDOWS_INFORMATION_H
#define ES_RUST_WINDOWS_INFORMATION_H

// The values of the system information page that Windows gives (es-utils/src/system_information.rs).

#include "es_rust_text.h"

extern "C"
{
	// The product, its version and its build. Build 22000 and later turns "Windows 10" into "Windows 11"
	void es_windows_version_text(EsText product, EsText version, EsText build, void* out, EsAppend append);
	// The processor name, its fallback identifier and architecture, and the logical processor count
	void es_windows_processor_text(EsText name, EsText identifier, EsText architecture, uint32_t logicalProcessors, void* out, EsAppend append);
	// The total memory in GB, rounded to a whole number when it is nearly one
	void es_windows_memory_text(uint64_t totalPhysicalBytes, void* out, EsAppend append);
	// The trimmed, distinct adapter names, then the driver description when none, joined with ", "
	void es_windows_graphics_text(EsTexts devices, EsText fallback, void* out, EsAppend append);
}

#endif   // ES_RUST_WINDOWS_INFORMATION_H
