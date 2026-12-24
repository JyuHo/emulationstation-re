#pragma once
#ifndef ES_APP_VERSUS_VERSUS_LOBBY_H
#define ES_APP_VERSUS_VERSUS_LOBBY_H

#include "versus/VersusMatch.h"

#include <optional>
#include <string>

// Finds the match of a friend, on the local network and in the public lobby of RetroArch
namespace VersusLobby
{
	// The local network first, then the public lobby of RetroArch. Waits for the answers: not for the thread of
	// the interface. "error" is a text for the player when nothing is found.
	std::optional<VersusRoom> findRoom(const VersusCode& code, std::string& error);

	// Asks the lobby of RetroArch. In HTTP, as RetroArch itself: the lobby does not always answer in HTTPS. What it says is
	// public, and nothing secret is sent. Empty when it does not answer.
	std::string ask(const std::string& url, std::string& error);
}   // namespace VersusLobby

#endif   // ES_APP_VERSUS_VERSUS_LOBBY_H
