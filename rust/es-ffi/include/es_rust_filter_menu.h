#pragma once
#ifndef ES_RUST_FILTER_MENU_H
#define ES_RUST_FILTER_MENU_H

// Part of es_rust.h: the page where the user filters the games (es-utils/src/filter_menu.rs). A filter is a FilterIndexType.

#include "es_rust_settings_page.h"

extern "C"
{
	enum class EsFilterMode : uint8_t
	{
		Full,
		Basic,
		Kid,
	};
	// In the order of the page. The names are constants
	void es_filter_menu(EsFilterMode mode, void* context, void (*add)(void* context, int32_t filter, EsRowLabel label));

	struct EsFilterValue
	{
		EsText sign;   // before the name, or nothing
		EsText name;   // to translate: the key, or a constant
	};
	EsFilterValue es_filter_value(int32_t filter, EsText key);
	// In the order of the list. names: "parent / genre". place: in names
	void es_filter_genres(EsTexts names, void* context, void (*add)(void* context, size_t place, EsText name, bool isChild));

	// What the user can write on a game, and the signs of the tags of a game ("a,b"). The texts are constants
	void es_tags(void* context, void (*add)(void* context, EsText name, EsText sign));
	void es_tag_signs(EsText names, void* context, void (*add)(void* context, EsText sign));
	EsFilterMode es_filter_mode_for(bool isKid, bool isFull);
	bool es_filter_resets_system_filter(bool hasSelection, size_t selectedCount, size_t total);
}

#endif   // ES_RUST_FILTER_MENU_H
