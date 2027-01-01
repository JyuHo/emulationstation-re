#pragma once
#ifndef ES_RUST_VERSUS_APP_H
#define ES_RUST_VERSUS_APP_H

// The remaining rules of the matches (es-utils/src/versus_app.rs): server address and messages,
// joining a friend's match, cartridges, and the games that ES has. C++ keeps sockets, threads,
// objects, files and the host.

#include "es_rust_text.h"
#include "es_rust_tunnel.h"

#include <stddef.h>
#include <stdint.h>

extern "C"
{
	struct EsVersus;

	// A piece of a message for the player: translated text to pass to _(), or raw bytes
	struct EsVersusPiece
	{
		EsText text;
		bool isTranslated;
	};
	typedef void (*EsVersusSay)(void* out, EsVersusPiece piece);

	// The address of the site of matches: https://online.emulationstation-re.org when chosen is empty
	void es_versus_server_page(EsText chosen, void* out, EsAppend append);
	// The same address for the WebSocket of the server
	void es_versus_server_socket(EsText address, void* out, EsAppend append);
	// Why the server refused a request, or did not answer
	EsVersusPiece es_versus_server_explain(int64_t status);
	// Why the server closed a match: the first two bytes of reason are a number
	EsVersusPiece es_versus_socket_explain(EsText reason);

	// Why the game cannot be played here: its core or Flycast is not installed
	void es_versus_not_installed(bool isFlycast, EsText core, void* out, EsVersusSay say);

	// What `VersusJoin::check` and `VersusAgreement::refusal` need from C++. Each callback is
	// only called when the decision needs it.
	struct EsVersusJoinHost
	{
		void* context;
		// The advice of `VersusFiles::advice()`
		void (*advice)(void* context, void* out, EsAppend append);
		// `VersusGames::readPrints(versus, game, prints)`
		bool (*readPrints)(void* context, EsVersusPrints* prints);
	};
	enum class EsVersusJoinResult : uint8_t
	{
		Ok,
		Error,
		Question,
	};
	// The decision of `VersusJoin::check`. The message pieces are given to `say`.
	EsVersusJoinResult es_versus_join_check(bool isFlycast, EsText name, EsText core, bool filesRight, bool filesDifferent, const EsVersusJoinHost* host,
	    EsVersusPrints theirs, void* out, EsVersusSay say);
	// Why the host cannot play, or false. On true, prints is unchanged; on false, it has the prints read.
	bool es_versus_refusal(bool isFlycast, EsText name, EsText core, bool filesRight, bool filesDifferent, const EsVersusJoinHost* host, EsVersusPrints* prints,
	    void* out, EsVersusSay say);

	// The other messages of a match
	void es_versus_unknown_game(EsText id, void* out, EsVersusSay say);
	void es_versus_cannot_start(void* out, EsVersusSay say);
	void es_versus_nobody_came(void* out, EsVersusSay say);
	// Give the message and return true only when it is needed
	bool es_versus_host_cannot_start(bool errorEmpty, void* out, EsVersusSay say);
	bool es_versus_host_timeout(bool errorEmpty, bool cancelled, void* out, EsVersusSay say);
	// The address of the host in the room of this computer: 127.0.0.1
	EsText es_versus_host_room_address(void);

	// The index of the first definition with this id, or -1. A null list or item also gives -1.
	int64_t es_versus_find_by_id(EsText id, const EsVersus* const* versus, size_t count);

	// The .json files among the paths, in their order. `add` receives each as one item.
	void es_versus_definition_files(const EsText* files, size_t count, void* out, EsAppend add);
	// The places of the definitions once sorted by name, as std::ranges::sort. False on a null pointer or item.
	bool es_versus_sort_by_name(const EsVersus* const* versus, size_t count, size_t* order);

	// What the game rules need from C++. Handles are opaque.
	struct EsVersusGamesHost
	{
		void* context;

		// SystemData::sSystemVector
		size_t (*systemCount)(void* context);
		void* (*systemAt)(void* context, size_t index);
		bool (*isGameSystem)(void* context, void* system);
		bool (*isCollection)(void* context, void* system);
		bool (*hasRoot)(void* context, void* system);
		bool (*hasPlatformId)(void* context, void* system, uint32_t platform);

		// getRootFolder()->getFilesRecursive(GAME) of a system; the list stays until the next listFiles
		bool (*listFiles)(void* context, void* system);
		size_t (*fileCount)(void* context);
		void* (*fileAt)(void* context, size_t index);
		bool (*isRemote)(void* context, void* file);
		void (*filePath)(void* context, void* file, void* out, EsAppend append);
		// es_versus_check(versus, path, {}, ...) == Right
		bool (*fileIsRight)(void* context, const EsVersus* versus, void* file);
	};

	// The game on this computer, or null
	void* es_versus_find_arcade(const EsVersus* versus, const EsVersusGamesHost* host);
	void* es_versus_find_cartridge(const EsVersus* versus, const EsVersusGamesHost* host);
	void* es_versus_find_game(const EsVersus* versus, const EsVersusGamesHost* host);
	// The first definition of a room, its index or -1, and its game in *game when not null
	int64_t es_versus_find_in_list(EsText roomGame, EsVersusPrints roomPrints, const EsVersus* const* versus, size_t count, const EsVersusGamesHost* host,
	    void** game);

	// "Streets of Rage 2" for "Streets of Rage 2 (USA).zip"
	void es_versus_cartridge_title(EsText path, void* out, EsAppend append);
}

#endif   // ES_RUST_VERSUS_APP_H
