#pragma once
#ifndef ES_RUST_THEME_FILES_H
#define ES_RUST_THEME_FILES_H

// Part of es_rust.h: the files with what the user chose for each theme (es-utils/src/theme_files.rs).

#include "es_rust_text.h"

extern "C"
{
	// The setting of a choice of a theme, like "colorset"
	void es_theme_setting(EsText choice, void* out, EsAppend append);
	void es_theme_system_setting(EsText themeFolder, EsText choice, void* out, EsAppend append);   // when it is only for some systems

	// Both must not throw
	typedef void (*EsGetSetting)(EsText name, void* out, EsAppend append);
	typedef void (*EsAddSetting)(void* out, EsText name, EsText value);
	// The content of the file, empty if the user chose nothing. "systems" and "themeFolders" have the same length
	void es_theme_file_write(const EsTexts* choices, const EsTexts* systems, const EsTexts* themeFolders, EsGetSetting get, void* out, EsAppend append);
	void es_theme_file_read(EsText file, void* out, EsAddSetting add);
}

#endif   // ES_RUST_THEME_FILES_H
