#pragma once
#ifndef ES_RUST_THEME_PAGE_H
#define ES_RUST_THEME_PAGE_H

#include "es_rust_settings_page.h"

// The page that customizes a theme, or the list of the games of one system (es-utils, theme_page.rs)
extern "C"
{
	enum class EsCommonValue : uint8_t   // how the value for all the systems is kept, and shown
	{
		Choice,   // in a text
		Switch,
		Number,
		Text,   // in capitals
	};
	struct EsListOption
	{
		EsRowLabel group;   // empty: under the same title as the one before
		EsRowLabel label;
		EsText key;   // the setting is "<system>.<key>"
		EsCommonValue common;
		bool reloadsGames;
		bool resetsNames;
	};
	void es_list_options(void* context, void (*add)(void* context, size_t at, const EsListOption* option));
	void es_list_option_choices(size_t at, EsText current, void* context, void (*add)(void* context, const EsRowLabel* label, EsText value, bool isChosen));
	EsRowLabel es_list_option_default(size_t at, EsText common);   // what the system has when it does not choose: valid as long as "common"

	// The value to keep for a choice of the theme, or nothing if it is the usual one. "common": what is chosen for all the systems
	EsText es_theme_kept_choice(EsText chosen, bool isSystem, EsText common, EsText theme);
	void es_theme_grid_setting(EsText size, void* out, EsAppend append);   // "5x3" is kept as "5 3"
	void es_theme_reset(EsTexts settings, EsTexts systems, void (*empty)(EsText name));   // gives the settings to empty
	bool es_theme_is_own_view(EsText view);   // ES translates its name

	// The interface page shows the theme configuration when the theme has subsets or a grid view
	bool es_theme_shows_configuration(bool hasSubsets, bool hasGridView);
	struct EsThemeStyleView
	{
		EsText name;
		EsText displayName;
	};
	struct EsThemeStyleViews
	{
		const EsThemeStyleView* items;
		size_t count;
	};
	// The styles of the list of the interface page: automatic, then the views of the theme or ES's four styles
	void es_theme_simple_styles(EsThemeStyleViews views, bool hasSystem, EsText preference, bool preferenceExists, void* context, void (*add)(void* context, const EsRowLabel* label, EsText value, bool isChosen));
	// The same for the theme configuration page. Returns whether the list of styles is shown
	bool es_theme_config_styles(EsThemeStyleViews views, bool hasSystem, EsText preference, bool preferenceExists, void* context, void (*add)(void* context, const EsRowLabel* label, EsText value, bool isChosen));
	// The sizes of the grid, with the one of the override chosen
	void es_theme_grid_size_choices(float overrideX, float overrideY, void* context, void (*add)(void* context, const EsRowLabel* label, EsText value, bool isChosen));
	// The subsets in the order of the page: the ones that apply to some views come last. Gives their places
	void es_theme_subset_order(const uint8_t* hasApplies, size_t count, void* out, void (*add)(void* out, size_t place));
}

#endif   // ES_RUST_THEME_PAGE_H
