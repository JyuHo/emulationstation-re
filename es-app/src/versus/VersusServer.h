#pragma once
#ifndef ES_APP_VERSUS_VERSUS_SERVER_H
#define ES_APP_VERSUS_VERSUS_SERVER_H

#include <cstdint>
#include <string>

// Who the server found
struct VersusOpponent
{
	std::string name;
	std::string code;     // of the match, as if a friend gave it
	std::string relay;    // the name of the best one for both
	std::string avatar;   // see OnlineAvatar::file. Empty without a profile
	uint16_t ping = 0;    // to expect, in milliseconds
	bool isHost = false;

	std::string label() const
	{
		return name + " (" + std::to_string(ping) + " ms)";
	}
};

// What a page asks to the server of the matches. These functions wait for the answer, and "error" is a text for the player.
// The other questions are in Rust
namespace VersusServer
{
	// Removes the player who has this key
	void forget(const std::string& key, std::string& error);

	// Puts the player on another key, with their ranking. Asking again does nothing more
	void replace(const std::string& key, const std::string& next, std::string& error);
}   // namespace VersusServer

#endif   // ES_APP_VERSUS_VERSUS_SERVER_H
