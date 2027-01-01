#pragma once
#ifndef ES_RUST_THEME_SET_H
#define ES_RUST_THEME_SET_H

// Rules of the theme sets (es-utils/src/theme_set.rs): hidden folders, the path of a theme and the
// chosen set. C++ keeps the folders, the map and the Settings.

#include "es_rust_text.h"

extern "C"
{
	// True when the name of a folder starts with a dot
	bool es_theme_set_hidden(EsText name);

	// The path of the theme of a system in a theme set
	void es_theme_set_path(EsText setPath, EsText system, void* out, EsAppend append);

	struct EsThemeSetChoice
	{
		bool found;     // false when there is no set
		bool changed;   // true when the setting has to change to the first set
		size_t index;   // the chosen set, in the order of the names
	};

	// The chosen set of the names, in their order. The names are the keys of a map, sorted
	EsThemeSetChoice es_theme_set_choose(EsTexts names, EsText selected);
}

#endif   // ES_RUST_THEME_SET_H
