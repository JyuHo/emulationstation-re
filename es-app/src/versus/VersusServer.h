#pragma once
#ifndef ES_APP_VERSUS_VERSUS_SERVER_H
#define ES_APP_VERSUS_VERSUS_SERVER_H

#include <cstdint>
#include <memory>
#include <string>

class HttpReq;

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

// What a page asks to the server of the matches. The searches are in Rust
namespace VersusServer
{
	// Who waits for each game. Does not wait for the answer, that es_versus_waiting reads
	std::unique_ptr<HttpReq> askPlayers();

	// These two wait for the answer. "error" is a text for the player.

	// Removes the player who has this key
	void forget(const std::string& key, std::string& error);

	// Puts the player on another key, with their ranking. Asking again does nothing more
	void replace(const std::string& key, const std::string& next, std::string& error);
}   // namespace VersusServer

#endif   // ES_APP_VERSUS_VERSUS_SERVER_H
