#include "SaveStateConfigTokens.h"

std::string stateTokenPattern(const std::string& token)
{
	if (token == "3dsprogramid")
		return "([0-9A-Fa-f]{16})";
	if (token == "crc")
		return "([0-9A-Fa-f]{8})";
	if (token == "slot")
		return "($|[0-9]+)";
	if (token == "slot0")
		return "([0-9]+)";
	if (token == "slot00" || token == "slot2d")
		return "([0-9]{2})";

	// Names ES extracts from the ROM or the game: the rom file stem, PCSX2's
	// serial, DuckStation's serial, PPSSPP's disc prefix, Mupen64Plus' prefix
	// or header name, Dolphin's game ID.
	if (token == "romfilename" || token == "gamekey" || token == "ps2serial" || token == "ps1serial" ||
	    token == "pspprefix" || token == "n64prefix" || token == "n64name" || token == "dolphinid")
		return "(.*)";

	return "";
}
