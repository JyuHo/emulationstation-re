#pragma once
#ifndef ES_REFERENCE_N64_IDENTITY_H
#define ES_REFERENCE_N64_IDENTITY_H

#include <string>

// The identifiers Mupen64Plus puts in its save-state file names.
namespace reference::N64Identity
{
	// Directory holding Mupen64plus/mupen64plus.ini (usually the BIOS folder).
	void setDatabaseDirectory(const std::string& directory);

	// Format 1: the good name truncated to 32 bytes, a dash and the first 8 MD5 characters.
	std::string statePrefix(const std::string& romPath);

	// Format 0: the 20-byte ROM header name.
	std::string stateName(const std::string& romPath);

	// The database good name, or "<header name> (unknown rom)".
	std::string goodName(const std::string& romPath);
}   // namespace reference::N64Identity

#endif
