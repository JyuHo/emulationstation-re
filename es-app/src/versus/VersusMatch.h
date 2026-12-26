#pragma once
#ifndef ES_APP_VERSUS_VERSUS_MATCH_H
#define ES_APP_VERSUS_VERSUS_MATCH_H

#include "es_rust.h"
#include "versus/Versus.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

// Where the match of a friend is
struct VersusRoom
{
	std::string host;   // the name of the player
	std::string game;   // the name of its file
	std::string address;
	std::string session;   // of the relay, or nothing
	uint16_t port = 0;
	EsVersusPrints prints{};

	static std::optional<VersusRoom> findNear(const VersusCode& code);   // on the local network, takes one second
	static std::optional<VersusRoom> findInLobby(const std::string& json, const VersusCode& code, bool& isReadable);
};

// Reads the answer of the lobby about a relay: "address|port", as RetroArch wants it, or nothing when it is wrong
std::string readVersusRelay(const std::string& answer);

class VersusTunnel;

// What a launch needs for a match
struct VersusMatch
{
	std::shared_ptr<const Versus> versus;
	std::string nickname;
	std::string password;
	std::string ticket;               // of the server that found the opponent; a friend has none
	uint16_t ping = 0;                // to this opponent, in milliseconds; unknown for a friend
	bool announce = true;             // in the public lobby
	std::string relay;                // "address|port", or nothing
	std::optional<VersusRoom> room;   // the one to join; the host has none

	// RetroArch joins this port on this computer, and the code is given for it: it only knows how to ask the player
	std::shared_ptr<EsVersusBridge> bridge;
	uint16_t bridgePort = 0;

	std::shared_ptr<VersusTunnel> tunnel;   // for Flycast, which goes to the same port

	bool openBridge();   // to the room; false when it cannot

	bool isHost() const
	{
		return !room.has_value();
	}
};

#endif   // ES_APP_VERSUS_VERSUS_MATCH_H
