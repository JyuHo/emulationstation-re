#pragma once
#ifndef ES_RUST_LIBRARY_H
#define ES_RUST_LIBRARY_H

// The systems, and what is made from the games that the tree has (es_rust_game_tree.h): their paths, their names and their
// versions (es-utils/src/library.rs, file_paths.rs and game_version_rules.rs). Any thread can use them.

#include "es_rust.h"
#include "es_rust_game_tree.h"

class SystemData;

extern "C"
{
	struct EsNewSystem
	{
		SystemData* value;
		EsText name;
		EsText startPath;
		EsTexts extensions;
		bool isArcade;   // its games have the names of the roms of MAME
		bool isImageViewer;
		bool isCollection;
	};
	uint32_t es_library_add_system(const EsNewSystem* system);   // never zero, nor the number of another
	void es_library_set_root(uint32_t system, EsTreeId root);
	void es_library_remove_system(uint32_t system);
	void es_library_forget_versions();   // when a game has another parent. The tree does it for its changes

	// What ES knows of its systems and of its games. Nothing holds the library when it is asked
	struct EsLibraryHost
	{
		EsMetadataHost fields;
		uint32_t (*group)(SystemData* system);   // the one that shows this system as a folder, or zero
		bool (*isInGroup)(SystemData* system);
		bool (*showsFileNames)(SystemData* system);
		void (*collectionsName)(void* out, EsAppend append);   // of the system that has the collections of the user
		void (*loadArcade)();                                  // the names of the arcade games (es_arcade_share)
		bool drawsBooks;
		bool (*hasResource)(EsText name);
		void (*detectLanguage)(FileData* game);
		void (*language)(void* out, EsAppend append);
		bool (*hasStates)(FileData* game);
		bool (*hasAchievements)(SystemData* system);
	};

	enum EsGameText : uint8_t
	{
		ES_GAME_PATH,
		ES_GAME_DISPLAY_NAME,   // the one of its file, that arcade games have translated
		ES_GAME_NAME,
		ES_GAME_CONFIGURATION,   // its name in the settings
		ES_GAME_BREADCRUMB,      // the names of the folders that lead to it
		ES_GAME_VERSION_LABEL,
		ES_GAME_VERSION_BADGES
	};
	void es_game_text(const EsLibraryHost* host, EsTreeId game, EsGameText what, void* out, EsAppend append);

	// The medias of a game: those of its fields, those beside its file, or those of its parent (game_media_paths.rs)
	enum EsGameMedia : uint8_t
	{
		ES_GAME_MEDIA_IMAGE,
		ES_GAME_MEDIA_THUMBNAIL,
		ES_GAME_MEDIA_THUMBNAIL_OR_IMAGE,
		ES_GAME_MEDIA_VIDEO,
		ES_GAME_MEDIA_MARQUEE
	};
	void es_game_media(const EsLibraryHost* host, EsTreeId game, EsGameMedia media, void* out, EsAppend append);   // empty if it has none
	bool es_game_has_medias(const EsLibraryHost* host, EsTreeId game);
	void es_game_field_pictures(const EsLibraryHost* host, EsTreeId game, void* out, EsAppend add);   // the ones of its fields

	// The versions of a game: one of them is the parent of the others
	enum EsGameVersion : uint8_t
	{
		ES_VERSION_PARENT,         // null if it has none
		ES_VERSION_MEDIA_PARENT,   // whose medias can stand for the missing ones, or null
		ES_VERSION_GROUP_PARENT,   // or the game itself
		ES_VERSION_DEFAULT         // the one that starts, or the game itself
	};
	enum EsGameVersions : uint8_t
	{
		ES_VERSIONS_CHILDREN,
		ES_VERSIONS_GROUP   // the parent and its children. The one that starts is the first
	};
	FileData* es_game_version(const EsLibraryHost* host, EsTreeId game, EsGameVersion what);
	void es_game_versions(const EsLibraryHost* host, EsTreeId game, EsGameVersions what, void* out, EsTreeGive give);
	bool es_game_has_versions(const EsLibraryHost* host, EsTreeId game);                              // whether a list shows this game for its versions
	void es_game_choose_version(const EsLibraryHost* host, EsTreeId game, const EsTreeId* version);   // null chooses the parent
	bool es_game_asks_version(const EsLibraryHost* host, EsTreeId game);
	bool es_game_is_entry_of(const EsLibraryHost* host, EsTreeId cursor, EsTreeId game);
	void es_game_parent_extensions(const EsLibraryHost* host, EsTreeId game, void* out, EsAppend append);   // of the games that can be its parent

	struct EsTreeIds
	{
		const EsTreeId* items;
		size_t count;
	};
	// Gives the games of the systems that another version stands for in this list
	void es_game_hidden_versions(const EsLibraryHost* host, EsTreeIds items, bool isCollection, void* out, EsTreeGive give);
}

#endif   // ES_RUST_LIBRARY_H
