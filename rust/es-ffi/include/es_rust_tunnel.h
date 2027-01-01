// The matches that go through the server. Included by es_rust.h.

#pragma once
#ifndef ES_RUST_TUNNEL_H
#define ES_RUST_TUNNEL_H

#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>

extern "C"
{
	struct EsVersus;
	struct EsVersusWatch;
	struct EsVersusTunnel;

	// Short sums of the game and of the core
	struct EsVersusPrints
	{
		uint16_t game;
		uint16_t core;
	};

	// What both players say before the game starts
	struct EsVersusHello
	{
		bool isReady;   // the host proposes the game, then the other one is ready
		EsVersusPrints prints;
		EsText game;   // the id of the definition; in the message that was read
	};

	// The end of the tunnel on this computer. "port" is for the game, which goes there; the RetroArch of the host listens
	// there. Null when it cannot
	EsVersusTunnel* es_versus_open_tunnel(bool isFlycast, bool isHost, uint16_t* port);
	void es_versus_close_tunnel(EsVersusTunnel* tunnel);
	// Can be read once the game has something to say, until the next call. -1 when there is nothing to wait for
	int32_t es_versus_tunnel_socket(const EsVersusTunnel* tunnel);
	void es_versus_hang_up(EsVersusTunnel* tunnel);   // the other player has left, or the server
	// The message to send, if it is time to. Gives how long to wait for the next one, in milliseconds
	int32_t es_versus_gather(EsVersusTunnel* tunnel, void* out, EsAppend append);
	void es_versus_receive(EsVersusTunnel* tunnel, EsText message);   // from the other player

	void es_versus_relay_room(EsText code, void* out, EsAppend append);   // on the server
	void es_versus_token(EsText key, void* out, EsAppend append);         // how the server knows the player
	void es_versus_write_hello(const EsVersusHello* hello, void* out, EsAppend append);
	bool es_versus_read_hello(EsText message, EsVersusHello* hello);

	// As es_versus_watch, for Flycast: "folder" is where its script writes
	EsVersusWatch* es_versus_watch_script(const EsVersus* versus, EsText folder, size_t side, EsText started, EsText won, EsText lost, EsText draw);
}

#endif   // ES_RUST_TUNNEL_H
