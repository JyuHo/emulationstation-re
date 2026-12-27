#pragma once
#ifndef ES_RUST_NETPLAY_H
#define ES_RUST_NETPLAY_H

// Part of es_rust.h: the page of the NetPlay games (es-utils/src/netplay_lobby.rs). The names of the cores and of the
// games are compared by the functions of es_rust_choices.h.

#include "es_rust_settings_page.h"

extern "C"
{
	// A game that waits for players
	struct EsLobbyGame
	{
		EsText name;
		EsText user;
		EsText country;   // "lan" on the local network
		EsText frontend;
		EsText core;
		EsText version;   // of RetroArch
		EsText crc;       // in capital letters, or empty
		EsText ip;        // of the relay if the game uses one, as the two below
		EsText session;
		int32_t port;
		bool hasPassword;
		bool hasWatchPassword;
	};
	typedef void (*EsAddLobbyGame)(void* context, const EsLobbyGame* game);
	bool es_lobby_read(EsText json, bool onlyRelay, void* context, EsAddLobbyGame add);   // false if it is not a list

	static constexpr size_t ES_LOBBY_ANSWER_SIZE = 688;   // of a computer of the local network
	void es_lobby_answer(EsText packet, EsText ip, void* context, EsAddLobbyGame add);

	// What this computer has for a game
	struct EsLobbyFound
	{
		bool isLan;
		bool isHere;
		bool isSameFile;
		bool hasCore;
	};
	struct EsLobbyFounds
	{
		const EsLobbyFound* items;
		size_t count;
	};
	// Gives the name of a group, or an empty name and the place of a game
	void es_lobby_rows(EsLobbyFounds games, bool showsMissing, void* context, void (*add)(void* context, EsRowLabel group, size_t place));
	EsRowLabel es_lobby_file(EsLobbyFound found, EsText crc, EsText* sign);   // of a game that is here
}

#endif   // ES_RUST_NETPLAY_H
