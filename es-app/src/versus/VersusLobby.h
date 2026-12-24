#pragma once
#ifndef ES_APP_VERSUS_VERSUS_LOBBY_H
#define ES_APP_VERSUS_VERSUS_LOBBY_H

#include "versus/VersusMatch.h"

#include <optional>
#include <string>

// Finds the players and the relays, on the local network and in the public lobby of RetroArch
namespace VersusLobby
{
	// The local network first, then the public lobby of RetroArch. Waits for the answers: not for the thread of
	// the interface. "error" is a text for the player when nothing is found.
	std::optional<VersusRoom> findRoom(const VersusCode& code, std::string& error);

	// The relay that the player chose, or an empty text without one. RetroArch can ask by itself, but it often fails, and
	// then it opens a port of the router without a word. Waits, and says why in "error" when it gives nothing.
	std::optional<std::string> findRelay(std::string& error);
}   // namespace VersusLobby

#endif   // ES_APP_VERSUS_VERSUS_LOBBY_H
