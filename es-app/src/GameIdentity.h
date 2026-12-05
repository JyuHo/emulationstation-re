#pragma once

#ifndef ES_APP_GAME_IDENTITY_H
#define ES_APP_GAME_IDENTITY_H

#include <string>

// Game identifiers used by emulator save-state file names. Only the disc
// header is read, never the whole image.
namespace GameIdentity
{
	// Six-character GameCube/Wii game ID (GALE01...). Works for ISO/GCM and
	// the uncompressed disc header stored in RVZ/WIA files.
	std::string dolphinGameId(const std::string& path);

	// PlayStation 2 serial (SLUS-21423) read from SYSTEM.CNF inside an ISO or
	// a raw 2352-byte BIN image.
	std::string ps2Serial(const std::string& path);

	// PlayStation serial (SLUS-00594) read the same way; DuckStation names
	// its save states after it.
	std::string ps1Serial(const std::string& path);

	// Exposed for tests: extract and normalize the serial from SYSTEM.CNF.
	std::string parsePs2Serial(const std::string& systemCnf);
	std::string parsePs1Serial(const std::string& systemCnf);
}   // namespace GameIdentity

#endif
