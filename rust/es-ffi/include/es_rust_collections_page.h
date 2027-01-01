#pragma once
#ifndef ES_RUST_COLLECTIONS_PAGE_H
#define ES_RUST_COLLECTIONS_PAGE_H

// Part of es_rust.h: the page of the collections (es-utils/src/collections_page.rs), and the entries of the guns in the
// one of the controllers (es-utils/src/settings_page/controllers.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	bool es_systems_are_by_maker(EsText order, bool hasMakers);

	struct EsListedCollection
	{
		int32_t kind;   // CollectionSystemType
		bool isAlwaysShown;
		bool hasGames;
	};
	struct EsListedCollections
	{
		const EsListedCollection* items;
		size_t count;
	};
	// "group" is the title of the group that the collection starts, or empty
	void es_collections_shown(EsListedCollections collections, void* out, void (*add)(void* out, size_t place, EsRowLabel group));

	// The systems that can leave a group. "isSystem" if the group is a system too
	void es_grouped_systems(EsText group, bool isSystem, EsTexts systems, bool hidesUnique, void* out, EsAppend add);

	// A setting that is a list of names, once some of the listed ones are chosen. False if it stays the same
	bool es_names_after(EsText setting, uint8_t separator, EsTexts listed, EsTexts chosen, void* out, EsAppend append);

	// Whether an automatic collection has games to show
	bool es_collections_has_games(bool isPopulated, bool hasChildren, bool hasArcadeSystem);
	// The custom collections in display order: editable ones first, then dynamic ones
	void es_collections_custom_order(const uint8_t* isDynamic, size_t count, void* out, void (*add)(void* out, size_t place));
	// The group names sorted by their bytes
	void es_collections_sorted_groups(EsTexts names, void* out, EsAppend append);
	// The setting key that tells that a system or a group leaves its group: <name>.ungroup
	void es_collections_ungroup_key(EsText name, void* out, EsAppend append);

	struct EsPluggedGun
	{
		EsText name;
		bool hasBorder;
	};
	struct EsPluggedGuns
	{
		const EsPluggedGun* items;
		size_t count;
	};
	void es_gun_pages(EsPluggedGuns guns, EsTexts pads, EsTexts mice, void* out, void (*add)(void* out, EsSettingsPart part, EsRowLabel label));
	void es_collections_appended(EsText shown, EsText name, void* out, EsAppend append);
}

#endif   // ES_RUST_COLLECTIONS_PAGE_H
