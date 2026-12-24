#pragma once

#ifndef ES_REFERENCE_GAME_IDENTITY_H
#define ES_REFERENCE_GAME_IDENTITY_H

#include <string>

// Game identifiers used by emulator save-state file names. Only the disc
// header is read, never the whole image.
namespace reference::GameIdentity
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

	// "<DISC_ID>_<DISC_VERSION>" (ULUS10041_1.00) read from PSP_GAME/PARAM.SFO;
	// PPSSPP names its save states after it.
	std::string pspStatePrefix(const std::string& path);

	// Exposed for tests: extract and normalize the serial from SYSTEM.CNF,
	// and the prefix from a PARAM.SFO payload.
	std::string parsePs2Serial(const std::string& systemCnf);
	std::string parsePs1Serial(const std::string& systemCnf);
	std::string parsePspParamSfo(const std::string& sfo);
}   // namespace reference::GameIdentity

#endif
