#pragma once
#ifndef ES_RUST_THEME_SUBSET_H
#define ES_RUST_THEME_SUBSET_H

// Rules of the views and subsets of a theme (es-utils/src/theme_subset.rs).
// The theme, its views and its subsets stay in C++.

#include "es_rust_text.h"

extern "C"
{
	struct EsThemeViewName
	{
		EsText name;
		EsText displayName;
	};

	struct EsThemeViewNames
	{
		const EsThemeViewName* items;
		size_t count;
	};

	// The fields of a subset that its rules read
	struct EsThemeSubsetInput
	{
		EsText subset;
		EsText name;
		EsTexts appliesTo;
	};

	struct EsThemeSubsets
	{
		const EsThemeSubsetInput* items;
		size_t count;
	};

	// The views that can be chosen: all but menu, system, screen and splash, with the name as
	// display name when it is empty
	void es_theme_views_of_theme(EsThemeViewNames views, void* out, void (*add)(void* out, EsText name, EsText displayName));

	// The places of the subsets with this name, in their order
	void es_theme_subset_matches(EsThemeSubsets subsets, EsText subset, void* out, void (*add)(void* out, size_t place));

	// The names of the subsets that apply to the view (all when it is empty), in their order and once each
	void es_theme_subset_names(EsThemeSubsets subsets, EsText ofView, void* out, void (*add)(void* out, EsText name));

	// The name of the first subset with this name, or nothing
	void es_theme_subset_default_value(EsThemeSubsets subsets, EsText subsetName, void* out, EsAppend append);
}

#endif   // ES_RUST_THEME_SUBSET_H
