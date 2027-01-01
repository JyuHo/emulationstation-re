#pragma once
#ifndef ES_RUST_GAME_VERSION_RULES_H
#define ES_RUST_GAME_VERSION_RULES_H

// The rules of the parent/clone versions of the games (es-utils/src/game_version_rules.rs): the parent of a
// game, its media parent, its default version, the versions of a list, the MAME clone preparation of the index,
// and the labels/badges of versions. C++ keeps FileData, the index of the folder, its metadata and its files.

#include "es_rust_text.h"

extern "C"
{
	// Receives a handle of the host; it is only valid during the call.
	typedef void (*EsGameVersionNodeAdd)(void* out, void* node);
	typedef void (*EsGameVersionTextAdd)(void* out, EsText text);

	struct EsGameVersionRulesHost
	{
		void* context;

		bool (*groupingEnabled)(void* context);
		void* (*sourceFile)(void* context, void* file);
		void* (*system)(void* context, void* file);
		void* (*rootFolder)(void* context, void* system);
		void* (*findParentGame)(void* context, void* root, void* game);
		void (*findChildGames)(void* context, void* root, void* game, void* out, EsGameVersionNodeAdd add);
		uint8_t (*fileType)(void* context, void* file);
		void (*filePath)(void* context, void* file, void* out, EsAppend append);
		void (*displayName)(void* context, void* file, void* out, EsAppend append);
		void (*metadata)(void* context, void* file, uint8_t id, void* out, EsAppend append);
		void (*setMetadata)(void* context, void* file, uint8_t id, EsText value);
		bool (*hasPlatformArcade)(void* context, void* system);
		bool (*hasPlatformNeoGeo)(void* context, void* system);
		void (*mameCloneOf)(void* context, EsText stem, void* out, EsAppend append);
		void* (*environment)(void* context, void* file);           // getSystemEnvData(), or null
		void* (*systemEnvironment)(void* context, void* system);   // SystemData::getSystemEnvData(), or null
		void (*envStartPath)(void* context, void* environment, void* out, EsAppend append);
		size_t (*envExtensionCount)(void* context, void* environment);
		void (*envExtensionAt)(void* context, void* environment, size_t index, void* out, EsAppend append);
		bool (*boolSetting)(void* context, void* system, EsText name);
		void (*detectLanguageAndRegion)(void* context, void* file, bool overwrite);
		void (*locale)(void* context, void* out, EsAppend append);
		bool (*saveStateEnabled)(void* context, void* file);
		bool (*saveStateExists)(void* context, void* file, void* system);
		bool (*systemCheevosSupported)(void* context, void* system);
	};

	void* es_file_parent_game(const EsGameVersionRulesHost* host, void* file);
	void es_file_child_games(const EsGameVersionRulesHost* host, void* file, void* out, EsGameVersionNodeAdd add);
	void* es_file_media_parent(const EsGameVersionRulesHost* host, void* file);
	void* es_file_version_group_parent(const EsGameVersionRulesHost* host, void* file);
	bool es_file_has_versions(const EsGameVersionRulesHost* host, void* file);
	void* es_file_default_version(const EsGameVersionRulesHost* host, void* file);
	void es_file_set_default_version(const EsGameVersionRulesHost* host, void* file, void* version);
	bool es_file_ask_version_at_launch(const EsGameVersionRulesHost* host, void* file);
	// Writes the place of the parent of each game, or -1.
	void es_file_versions_parents(const EsGameVersionRulesHost* host, const void* const* games, size_t count, int64_t* places);
	bool es_game_version_is_entry_of(const EsGameVersionRulesHost* host, void* cursor, void* game);
	void es_game_versions_of(const EsGameVersionRulesHost* host, void* game, void* out, EsGameVersionNodeAdd add);
	// `game` can be null. Each extension once, in the order of the host set.
	void es_game_version_parent_extensions(const EsGameVersionRulesHost* host, void* game, void* out, EsGameVersionTextAdd add);
	void es_game_version_label(const EsGameVersionRulesHost* host, void* version, void* out, EsAppend append);
	void es_game_version_badges(const EsGameVersionRulesHost* host, void* version, void* out, EsAppend append);
	void es_game_hidden_versions(const EsGameVersionRulesHost* host, const void* const* items, size_t count, bool isCollection, void* out, EsGameVersionNodeAdd add);
}

#endif   // ES_RUST_GAME_VERSION_RULES_H
