#pragma once
#ifndef ES_RUST_UI_THEME_META_H
#define ES_RUST_UI_THEME_META_H

// The remaining rules of the interface settings and of the save of the metadata page (es-utils/src/ui_theme_meta.rs,
// theme_page.rs, metadata_editor.rs). C++ keeps the settings, the files, the games and the dialog.

#include "es_rust_text.h"

struct EsMetadataHost;
struct EsGenres;

extern "C"
{
	// The themes in the order of their names, without regard to case (GuiMenuUI.cpp)
	void es_ui_theme_sort(EsTexts names, void* out, void (*add)(void* out, EsText name));

	typedef void (*EsUiThemeEmpty)(void* context, EsText name);
	typedef void (*EsUiThemeResetView)(void* context, size_t index);
	// Empties the settings of the old theme and of its subsets, then resets the view of each system (GuiMenuUI.cpp)
	void es_ui_theme_change_reset(EsTexts settings, size_t systemCount, void* context, EsUiThemeEmpty empty, EsUiThemeResetView resetView);

	// Empties the subsets of the theme of a system when its view changed; true when it changed
	// (GuiGamelistOptionsDestructor.cpp)
	bool es_ui_gamelist_clear_subsets(EsText currentMode, EsText selectedMode, EsText themeFolder, EsTexts settings, void* context, EsUiThemeEmpty empty);

	// A row of the metadata page. "stored" is the value of the game as it keeps it, "resolved" the one of MetaDataList::get
	struct EsUiMetadataRow
	{
		size_t id;
		EsText shown;
		EsText stored;
		EsText resolved;
	};
	// The linked files outside the folder of the gamelist that the game does not have yet, sorted and without
	// duplicates (GuiMetaDataEdSave.cpp)
	void es_ui_metadata_outside_files(const EsUiMetadataRow* rows, size_t count, EsText root, const EsMetadataHost* host, void* out,
	    void (*add)(void* out, EsText value));

	typedef void (*EsUiMetadataSet)(void* context, size_t id, EsText value);
	typedef void (*EsUiMetadataCopy)(void* context, size_t id, EsText path, EsText root, void* out, EsAppend append);
	// Writes the changed rows. "copy" copies the file and returns its path, or the original path if it cannot copy it
	// (GuiMetaDataEdSave.cpp)
	void es_ui_metadata_keep(const EsUiMetadataRow* rows, size_t count, EsText root, EsTexts filesToCopy, const EsMetadataHost* host,
	    const EsGenres* genres, void* context, EsUiMetadataSet set, EsUiMetadataCopy copy);

	// The English names of the genres of a comma list of ids, or nothing without the loaded genres
	void es_ui_genre_from_ids(const EsGenres* genres, EsText ids, void* out, EsAppend append);
}

#endif   // ES_RUST_UI_THEME_META_H
