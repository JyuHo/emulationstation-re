#pragma once
#ifndef ES_RUST_COLLECTION_SYSTEMS_H
#define ES_RUST_COLLECTION_SYSTEMS_H

// The collections as systems: which ones there are, where they are shown, and what changes in them with a game
// (es-utils/src/collection_systems.rs).

#include "es_rust.h"

extern "C"
{
	void es_collections_of_theme(EsText theme, bool useCache, void* out, EsAppend add);   // gives the names that a theme draws, sorted
	void es_system_themes(EsText file, void* out, EsAppend add);   // gives the theme folder of each system of an es_systems.cfg
	// Gives each file of the folder of the user, with an empty name if it is not a collection
	void es_collections_of_user(EsText folder, bool useCache, void* out, void (*add)(void* out, EsText file, EsText name));

	bool es_extension_is_hidden(EsText setting, EsText file);   // `setting`: the HiddenExt of the system

	enum EsCollectionPlace : uint8_t
	{
		ES_COLLECTION_NOWHERE,
		ES_COLLECTION_ALONE,   // beside the systems
		ES_COLLECTION_TOGETHER   // in the one that has all the collections
	};
	struct EsShownCollection
	{
		bool isCustom;
		bool isPart;   // for a genre or an arcade system
		bool hasTheme;   // the theme has a folder for it
		bool hasLogo;
		bool showsEmpty;
		bool isEmpty;
		EsText grouping;   // the setting UseCustomCollectionsSystemEx
	};
	EsCollectionPlace es_collection_place(const EsShownCollection* shown);

	enum EsCollectionChange : uint8_t
	{
		ES_COLLECTION_SAME,
		ES_COLLECTION_UPDATE,   // the game stays there, with other data
		ES_COLLECTION_ADD,
		ES_COLLECTION_REMOVE
	};
	// What a collection does when a game changed
	EsCollectionChange es_collection_follow(EsText collection, bool isThere, bool isFavorite, EsText playCount, bool canBeAdded);

	bool es_setting_without(EsText setting, EsText name, void* out, EsAppend append);   // false if the name is not in the list

	bool es_collection_is_enabled(EsText setting, EsText name);   // whether a comma-separated setting lists it

	// Declarations of the collections of the genres and of the arcade systems
	struct EsCollectionDeclaration
	{
		int32_t type;   // CollectionSystemType
		EsText name;
		EsText themeFolder;
	};
	void es_collection_genre_declaration(int32_t genreId, EsText shortName, void* out, void (*set)(void* out, const EsCollectionDeclaration* decl));
	void es_collection_arcade_declaration(uint16_t arcadeNumber, EsText shortName, void* out, void (*set)(void* out, const EsCollectionDeclaration* decl));

	// The description of a non-empty collection, with the template that ngettext chose
	void es_collection_description(EsText format, int32_t count, EsText gamesList, void* out, EsAppend append);
	size_t es_collection_summary_count(void);

	// The theme folders of the collections, and the ones that no system uses
	struct EsCollectionThemeDecl
	{
		bool isCustom;
		EsText themeFolder;
	};
	// `custom`: -1 all, 0 automatic, 1 custom
	void es_collection_theme_folders(const EsCollectionThemeDecl* decls, size_t count, int32_t custom, void* out, EsAppend add);
	void es_collection_unused_theme_folders(EsTexts theme, EsTexts used, void* out, EsAppend add);
	bool es_collection_theme_folder_exists(EsTexts folders, EsText folder);

	// Paths and rules of the collections
	void es_collections_folder(EsText dataPath, void* out, EsAppend append);
	void es_collection_filtered_path(EsText dataPath, EsText name, void* out, EsAppend append);
	void es_collection_custom_config_path(EsText dataPath, EsText name, void* out, EsAppend append);
	void es_collection_filter_name(bool hasAttribute, EsText attribute, EsText file, void* out, EsAppend append);
	bool es_collection_selects_system(EsText name, bool isCollection, bool isGameSystem);
	bool es_collection_in_auto_collections(EsText name, bool isGameSystem, bool platformIgnore);
	bool es_collection_hidden_system(EsText hiddenSetting, bool showHidden, EsText name);

	bool es_collection_toggled_favorite(EsText current);   // true when the new value is true
	bool es_collection_is_favorites(EsText name);
	void es_collection_games_list(EsTexts names, void* out, EsAppend append);
	bool es_collection_genre_decl(int32_t parentId, int32_t genreId);
	int32_t es_collection_last_played_max();
	size_t es_collection_kept_games(size_t size, int32_t limit);

	enum EsCollectionView : uint8_t
	{
		ES_COLLECTION_VIEW_SYSTEM,
		ES_COLLECTION_VIEW_BUNDLE,   // in the one that has all the custom collections
		ES_COLLECTION_VIEW_PARENT_GROUP
	};
	// Which system shows the list of a collection
	EsCollectionView es_collection_view(bool isInBundle, bool isCollection, bool isGroupChild);
}

#endif   // ES_RUST_COLLECTION_SYSTEMS_H
