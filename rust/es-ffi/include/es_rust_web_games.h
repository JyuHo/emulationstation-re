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
}

#endif   // ES_RUST_WEB_GAMES_H
