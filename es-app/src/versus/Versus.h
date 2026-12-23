#pragma once
#ifndef ES_APP_VERSUS_VERSUS_H
#define ES_APP_VERSUS_VERSUS_H

#include "es_rust.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// A game where two players can play each other, and where its winner is in the memory. The definitions are in
// resources/versus, and the work is done in Rust: rust/es-utils/src/versus*.rs.
class Versus
{
  public:
	// Null when the definition is wrong, and "error" says why
	static std::shared_ptr<const Versus> read(std::string_view json, std::string& error);

	explicit Versus(EsVersus* versus);

	const std::string id;
	const std::string name;
	const std::string system;
	const std::string core;

	std::vector<std::string> games() const;   // names of files, without extension

	const EsVersus* get() const
	{
		return mVersus.get();
	}

  private:
	Versus(EsVersus* versus, const EsVersusInfo& info);

	std::unique_ptr<EsVersus, void (*)(EsVersus*)> mVersus;
};

// What a player gives to their friend
struct VersusCode
{
	std::string text;   // 7K3F-9QMT
	std::string password;

	static std::optional<VersusCode> create();
	static std::optional<VersusCode> read(const std::string& typed);
};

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

// What a launch needs for a match
struct VersusMatch
{
	std::shared_ptr<const Versus> versus;
	std::string nickname;
	std::string password;
	bool announce = true;             // in the public lobby
	std::string relay;                // "address|port", or nothing
	std::optional<VersusRoom> room;   // the one to join; the host has none

	// RetroArch joins this port on this computer, and the code is given for it: it only knows how to ask the player
	std::shared_ptr<EsVersusBridge> bridge;
	uint16_t bridgePort = 0;

	bool openBridge();   // to the room; false when it cannot

	bool isHost() const
	{
		return !room.has_value();
	}
};

#endif   // ES_APP_VERSUS_VERSUS_H
