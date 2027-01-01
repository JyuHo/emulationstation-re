#pragma once
#ifndef ES_RUST_WEB_GAMES_H
#define ES_RUST_WEB_GAMES_H

// What the web API tells and receives about the games (es-utils/src/web_games.rs). The fields have the numbers of MetaDataId.

#include "es_rust_text.h"

extern "C"
{
	struct EsWebGames;

	struct EsWebGame
	{
		EsText id;   // the MD5 of its path
		EsText path;
		EsText name;
		EsText system;
		EsText source;   // the system that has its medias
	};

	EsWebGames* es_web_games_new(bool isList);
	// `value` gives a field of the game. The medias are the addresses of the server, or their paths with `hasPaths`
	void es_web_games_add(EsWebGames* games, const EsWebGame* game, bool hasPaths, const void* context,
	    void (*value)(const void* context, uint8_t field, void* out, EsAppend append));
	void es_web_games_finish(EsWebGames* games, void* out, EsAppend append);   // gives the JSON text, and closes `games`

	void es_web_game_read(EsText json, void* out, void (*set)(void* out, uint8_t field, EsText value));   // the fields that a client sent
	int32_t es_web_game_media(EsText key, EsText contentType, void* out, EsAppend append);   // the field of a media and its extension, or -1
	void es_web_caps(EsText version, void* out, EsAppend append);   // the capabilities of the web API, as JSON

	struct EsWebSystem
	{
		EsText name;
		EsText fullName;
		EsText hardwareType;
		EsText manufacturer;
		int32_t releaseYear;
		EsText theme;
		EsTexts extensions;
		bool visible;
		EsText group;
		bool collection;
		bool gameSystem;
		bool groupSystem;
		int32_t totalGames;
		int32_t visibleGames;
		int32_t favoriteGames;
		int32_t playedGames;
		int32_t hiddenGames;
		EsText mostPlayedGame;
		bool hasLogo;
		EsText logo;
	};
	void es_web_system_json(const EsWebSystem* system, bool localpaths, void* out, EsAppend append);
	void es_web_system_list_json(const EsWebSystem* systems, size_t count, bool localpaths, void* out, EsAppend append);

	// Whether a system is a folder of the file manager (not a collection, not a group, with a root folder)
	bool es_web_is_folder_system(bool collection, bool groupSystem, bool gameSystem, bool hasRoot);

	// The MD5 of a path, which is the id of a game in the web API
	void es_web_game_id(EsText path, void* out, EsAppend append);

	// A node of the tree of a system, a game or a folder. The callbacks are only valid during the call
	typedef void (*EsWebObjectAdd)(void* out, void* object);
	struct EsWebGameTreeHost
	{
		void* context;
		void (*children)(void* context, void* folder, void* out, EsWebObjectAdd add);
		// A folder is walked into; anything else is a game or a placeholder
		bool (*isFolder)(void* context, void* child);
		void (*path)(void* context, void* child, void* out, EsAppend append);
	};
	// The first non-folder whose path has this MD5, or null
	void* es_web_find_file_by_id(const EsWebGameTreeHost* host, void* root, EsText id);
	// The non-folder entries in the order of the recursive walk
	void es_web_list_files(const EsWebGameTreeHost* host, void* root, void* out, EsWebObjectAdd add);

	// The systems and their games, for the launch page that finds a game by its path
	struct EsWebGameSearchHost
	{
		void* context;
		void (*systems)(void* context, void* out, EsWebObjectAdd add);
		bool (*isCollection)(void* context, void* system);
		bool (*isGameSystem)(void* context, void* system);
		void (*games)(void* context, void* system, void* out, EsWebObjectAdd add);
		void (*path)(void* context, void* game, void* out, EsAppend append);
		void (*fullPath)(void* context, void* game, void* out, EsAppend append);
	};
	// The first game of an eligible system whose full path or path matches, or null
	void* es_web_find_game_by_path(const EsWebGameSearchHost* host, EsText path);

	// The systems and collections that can hold a game path
	struct EsWebCollectionsHost
	{
		void* context;
		size_t (*systemCount)(void* context);
		void* (*systemAt)(void* context, size_t place);
		bool (*isCollection)(void* context, void* system);
		// collection->getRootFolder()->FindByPath(path) != nullptr
		bool (*hasPath)(void* context, void* system, EsText path);
	};
	void es_web_collections_with_path(const EsWebCollectionsHost* host, EsText path, void* out, EsWebObjectAdd add);

	// The body and status of the running game and idle pages of the web API
	void es_web_running_game_reply(EsText game, void* out, EsAppend append, uint16_t* status);
	void es_web_idle_reply(bool isIdle, void* out, EsAppend append, uint16_t* status);
}

#endif   // ES_RUST_WEB_GAMES_H
