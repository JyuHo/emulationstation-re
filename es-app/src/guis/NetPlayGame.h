#pragma once
#ifndef ES_APP_GUIS_NET_PLAY_GAME_H
#define ES_APP_GUIS_NET_PLAY_GAME_H

#include "es_rust_netplay.h"

#include <string>

class FileData;

// A game that waits for players, and what this computer has for it
struct NetPlayGame
{
	NetPlayGame(const EsLobbyGame& game, bool isLan);   // looks for its file, which can take time

	std::string name;
	std::string user;
	std::string country;
	std::string frontend;
	std::string core;
	std::string version;   // of RetroArch
	std::string crc;
	std::string ip;
	std::string session;
	int port;
	bool hasPassword;
	bool hasWatchPassword;

	FileData* file;   // null if it is not here
	EsLobbyFound found;
};

// The name of the file of a core of the lobby
std::string netPlayCore(const std::string& lobbyName);

#endif   // ES_APP_GUIS_NET_PLAY_GAME_H
