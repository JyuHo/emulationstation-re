#pragma once
#ifndef ES_REFERENCE_N3DS_ROM_H
#define ES_REFERENCE_N3DS_ROM_H

#include <string>

// Program ID (title ID) of a Nintendo 3DS ROM, as Azahar uses it in state names.
namespace reference::N3dsRom
{
	// Accepts .3ds/.cci (NCSD), and .cxi/.app (a single NCCH).
	bool programId(const std::string& path, std::string& id);
}   // namespace reference::N3dsRom

#endif
