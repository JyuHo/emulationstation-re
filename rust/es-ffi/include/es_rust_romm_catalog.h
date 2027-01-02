#pragma once
#ifndef ES_RUST_ROMM_CATALOG_H
#define ES_RUST_ROMM_CATALOG_H

#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>

// The games of a RomM server in the lists of ES, and their medias (es-utils, romm_catalog_state.rs,
// romm_catalog_inject.rs and romm_demand.rs)
extern "C"
{
	struct EsRommHost;

	// A system of es_systems.cfg
	struct EsRommSystem
	{
		EsText name;
		EsText fullName;
		EsText path;
		EsText extensions;   // separated by spaces
	};
	struct EsRommSystems
	{
		const EsRommSystem* items;
		size_t count;
	};
	// Before ES makes its systems: reads what is kept of the library of the server
	void es_romm_catalog_prepare(const EsRommHost* host, EsRommSystems systems);

	bool es_romm_catalog_active();   // whether there are games of a server
	bool es_romm_catalog_has_games(EsText system);
	void es_romm_catalog_system_full_name(EsText system, void* out, EsAppend append);   // even if ES does not show it
	int32_t es_romm_catalog_rom_id(EsText path);                                        // on the server, or 0
	int64_t es_romm_catalog_remote_size(EsText path);                                   // 0 if it is on this device
	// For the tests: all that ES knows of a game, or nothing. isRemote: only if it is not on this device
	void es_romm_catalog_describe(EsText path, bool isRemote, void* out, EsAppend append);

	// The games of a system of ES
	struct EsRommInjectHost
	{
		void* context;
		uint8_t (*existingKind)(void* context, EsText path);   // 0 none, 1 not a game, 2 a game
		void* (*gameOf)(void* context, EsText path);
		void* (*createGame)(void* context, EsText path);   // null when the system cannot load it
		bool (*fileExists)(void* context, EsText path);
		void (*setRemote)(void* context, void* game);
		void (*setMetadata)(void* context, void* game, int32_t field, EsText value);   // field is a MetaDataId
		void (*getMetadata)(void* context, void* game, int32_t field, void* out, EsAppend append);
		bool (*wasChanged)(void* context, void* game);
		void (*resetChanged)(void* context, void* game);
		void (*convertGenre)(void* context, void* game);
	};
	// Adds the games of the server. afterGamelist: gamelist.xml was read, and it is the only source of the games
	void es_romm_catalog_inject(const EsRommHost* host, EsText system, EsText startPath, bool afterGamelist, const EsRommInjectHost* games);

	// A list stopped on a game: its missing medias are downloaded in another thread. when: in seconds since 1970
	void es_romm_demand_show(const EsRommHost* host, EsText path, bool isRemote, int64_t when);
	void es_romm_demand_stop();   // waits for it

	// What a downloaded media fills in its game. image: the media that the lists show, or negative
	enum EsRommTarget : uint8_t
	{
		ES_ROMM_TARGET_NOTHING,
		ES_ROMM_TARGET_IMAGE,
		ES_ROMM_TARGET_FIELD   // of the media
	};
	EsRommTarget es_romm_media_apply_target(int32_t media, int32_t image, bool isImageOnly, bool hasImage);

	// The room that the medias take, and the most that they can take
	void es_romm_cache_text(const EsRommHost* host, void* out, EsAppend append);
}

#endif   // ES_RUST_ROMM_CATALOG_H
