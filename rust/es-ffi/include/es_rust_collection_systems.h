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

	// The folders and files of the collections
	void es_collection_folder(EsText data, void* out, EsAppend append);   // the folder of the collections of the user
	void es_collection_filtered_path(EsText data, EsText name, void* out, EsAppend append);   // <folder>/<name>.xcc
	void es_collection_custom_path(EsText data, EsText name, void* out, EsAppend append);   // <folder>/custom-<name>.cfg
	bool es_collection_is_enabled(EsText setting, EsText name);   // whether a comma-separated setting lists it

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
