#pragma once
#ifndef ES_APP_VERSUS_VERSUS_SERVER_H
#define ES_APP_VERSUS_VERSUS_SERVER_H

#include "es_rust.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

class HttpReq;

// Who the server found
struct VersusOpponent
{
	std::string name;
	std::string code;    // of the match, as if a friend gave it
	std::string relay;   // the name of the best one for both
	std::string avatar;   // see OnlineAvatar::file. Empty without a profile
	uint16_t ping = 0;    // to expect, in milliseconds
	bool isHost = false;

	std::string label() const
	{
		return name + " (" + std::to_string(ping) + " ms)";
	}
};

// The matchmaking of ES (server/ in the sources): it puts two players together and never sees the match. Every function
// waits for the answer, so none is for the thread of the interface. "error" is a text for the player.
class VersusServer
{
  public:
	// "isCancelled" is asked all the time
	explicit VersusServer(std::function<bool()> isCancelled);

	// Gives the ticket of this player
	std::optional<std::string> search(const std::string& request, std::string& error) const;

	// Up to half a minute: the server answers when it has something to say
	EsVersusSearchState wait(const std::string& ticket, VersusOpponent& opponent, std::string& error) const;

	// This player wants the match that was found. Waits as well, until the opponent has answered.
	EsVersusSearchState accept(const std::string& ticket, std::string& error) const;

	// Who waits for each game. Does not wait for the answer, that es_versus_waiting reads
	static std::unique_ptr<HttpReq> askPlayers();

	static void leave(const std::string& ticket);

	// Removes the player who has this key
	static void forget(const std::string& key, std::string& error);

	// Puts the player on another key, with their ranking. Asking again does nothing more
	static void replace(const std::string& key, const std::string& next, std::string& error);

  private:
	std::function<bool()> mIsCancelled;
};

#endif   // ES_APP_VERSUS_VERSUS_SERVER_H
