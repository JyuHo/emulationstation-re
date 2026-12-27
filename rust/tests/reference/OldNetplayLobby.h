#pragma once
#ifndef ES_REFERENCE_OLD_NETPLAY_LOBBY_H
#define ES_REFERENCE_OLD_NETPLAY_LOBBY_H

#include <cstdint>
#include <string>
#include <vector>

// The C++ code that es-utils/src/netplay_lobby.rs replaced: GuiNetPlayJson.cpp, GuiNetPlayLan.cpp, GuiNetPlayList.cpp.
// What looks for the file of a game is out of it.
struct OldLobbyEntry
{
	std::string username;
	std::string game_crc;
	std::string mitm_ip;
	std::string frontend;
	std::string ip;
	std::string country;
	int host_method = 0;
	bool has_password = false;
	std::string game_name;
	bool has_spectate_password = false;
	std::string core_name;
	int mitm_port = 0;
	std::string mitm_session;
	std::string retroarch_version;
	int port = 0;

	bool isLan = false;
	bool hasFile = false;
	bool isCrcValid = false;
	bool coreExists = false;
	int place = 0;
};

struct ad_packet
{
	uint32_t header;
	int32_t content_crc;
	int32_t port;
	uint32_t has_password;
	char nick[32];
	char frontend[32];
	char core[32];
	char core_version[32];
	char retroarch_version[32];
	char content[256];
	char subsystem_name[256];
};

bool oldLobbyFromJson(const std::string& json, bool onlyRelay, std::vector<OldLobbyEntry>& entries);
bool oldLobbyFromLan(const ad_packet& response, const std::string& ip, OldLobbyEntry& game);
// The names of the groups, and the places of the games after a "#"
std::vector<std::string> oldLobbyRows(const std::vector<OldLobbyEntry>& games, bool netPlayShowMissingGames);

#endif   // ES_REFERENCE_OLD_NETPLAY_LOBBY_H
