#pragma once
#ifndef ES_RUST_ONLINE_PLAY_H
#define ES_RUST_ONLINE_PLAY_H

// The matches on the internet. The code is in rust/es-utils/src/online_play

#include "es_rust.h"

extern "C"
{
	struct EsVersusFilesState
	{
		bool isRight;
		bool isDifferent;
	};

	// What the matches need from the rest of ES. Any thread can call the functions, which never throw
	struct EsOnlinePlayHost
	{
		void (*log)(uint8_t level, EsText text);
		void (*translate)(EsText text, void* out, EsAppend append);
		void (*setting)(EsText name, void* out, EsAppend append);
		void (*changeSetting)(EsText name, EsText value);
		bool (*usesFileCache)();
		// Until "socket" can be read, or can send when "sends", or until "other" can be read. False when the time is over
		bool (*wait)(int32_t socket, bool sends, int32_t other, int32_t milliseconds);
		void (*definitions)(void* out, EsAppend append);   // the folder of the games
		void (*program)(const EsVersus* versus, void* out, EsAppend append);   // the core or the emulator, or nothing
		void* (*findGame)(const EsVersus* versus, void* out, EsAppend append);   // a FileData and its path, or null
		EsVersusFilesState (*files)(const EsVersus* versus, void* game, void* out, EsAppend append);   // and what to do when they are wrong
	};

	// What a page and the work that it shows say to each other
	struct EsVersusProgress
	{
		void* context;
		bool (*isCancelled)(void* context);
		void (*tell)(void* context, EsText text);
	};

	// Remove the player from the server, or put them on another key with their ranking. These wait for the server, and "error"
	// stays empty when it is done
	void es_versus_forget_player(const EsOnlinePlayHost* host, EsText key, void* error, EsAppend append);
	void es_versus_replace_key(const EsOnlinePlayHost* host, EsText old, EsText next, void* error, EsAppend append);

	// The games that ES can play between two players, by their names. Each one is for es_versus_close
	void es_versus_load(const EsOnlinePlayHost* host, void* out, void (*add)(void* out, EsVersus* versus));

	struct EsVersusMatch;   // the tunnel to the other player
	struct EsVersusSearch;
	struct EsVersusWait;
	struct EsVersusReporter;

	// What both players agreed on, or why not. The texts are only valid during the call that gives it
	struct EsVersusMeeting
	{
		EsVersusMatch* match;   // null without one; for es_versus_close_match
		EsVersus* versus;       // the one of the host, for who joins, or null; for es_versus_close
		void* game;             // of who joins, or null
		EsText nickname;
		EsText password;
		EsText ticket;
		EsText error;
		EsText question;     // when the files are not the same
		uint16_t ping;
		uint16_t port;       // where the game goes on this computer, or where the RetroArch of the host listens
		uint16_t roomPort;   // of the match to join, or 0
	};
	typedef void (*EsSetVersusMeeting)(void* out, const EsVersusMeeting* meeting);   // must not throw

	// Waits for who types the code
	void es_versus_host(const EsOnlinePlayHost* host, const EsVersus* versus, void* game, EsText path, EsText code, uint32_t seconds,
	    const EsVersusProgress* progress, void* out, EsSetVersusMeeting set);
	// Looks for the match of a code. The host waits until es_versus_accept
	void es_versus_join(const EsOnlinePlayHost* host, EsText code, uint32_t seconds, const EsVersusProgress* progress, void* out, EsSetVersusMeeting set);
	void es_versus_accept(const EsVersusMatch* match);
	void es_versus_close_match(EsVersusMatch* match);

	// A quick match. Null without a game
	EsVersusSearch* es_versus_open_search(const EsOnlinePlayHost* host, const EsVersus* versus, void* game, EsText path);
	void es_versus_close_search(EsVersusSearch* search);
	void es_versus_run_search(const EsVersusSearch* search, const EsVersusProgress* progress, void* out, EsSetVersusMeeting set);
	// Waits for the opponent to accept too. False without an error when they are gone
	bool es_versus_accept_opponent(const EsVersusSearch* search, const EsVersusProgress* progress, void* error, EsAppend append);
	// Once both have accepted. The game can have changed since the start of the search
	void es_versus_meet_opponent(const EsVersusSearch* search, void* game, EsText path, const EsVersusProgress* progress, void* out, EsSetVersusMeeting set);
	void es_versus_leave_search(const EsVersusSearch* search);
	void es_versus_opponent(const EsVersusSearch* search, void* out, EsSetVersusOpponent set);   // the last one, if there is one

	// What the player sees of a search in the background. The context stays valid until es_versus_close_wait
	struct EsVersusScreen
	{
		void* context;
		bool (*isAway)(void* context);
		void (*notify)(void* context, EsText text);
		void (*ask)(void* context);
		uint8_t (*reply)(void* context);   // a VersusReply
		uint8_t (*close)(void* context);   // it is too late, if there is no reply yet; gives the one before
	};
	EsVersusWait* es_versus_start_wait(const EsOnlinePlayHost* host, const EsVersusSearch* search, const EsVersusScreen* screen);   // null when it cannot
	bool es_versus_waits_for(const EsVersusWait* wait, EsText id);
	void es_versus_cancel_wait(const EsVersusWait* wait);   // does not wait for its end
	void es_versus_close_wait(EsVersusWait* wait);

	// Tells the server what happens in a match. "tell" receives what it changed, until es_versus_close_news. Null when it cannot
	EsVersusReporter* es_versus_start_news(const EsOnlinePlayHost* host, EsText ticket, const EsVersusWatch* watch, void* out, void (*tell)(void* out, EsText text));
	void es_versus_leave_news(const EsVersusReporter* reporter);   // the emulator is closed
	void es_versus_close_news(EsVersusReporter* reporter);
}

#endif   // ES_RUST_ONLINE_PLAY_H
