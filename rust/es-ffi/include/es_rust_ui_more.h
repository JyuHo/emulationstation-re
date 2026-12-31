#pragma once
#ifndef ES_RUST_UI_MORE_H
#define ES_RUST_UI_MORE_H

// Part of es_rust.h: the remaining rules of the pages of the interface (es-utils/src/key_editor.rs, ...).

#include "es_rust_settings_page.h"

extern "C"
{
	// The tabs of the page of the keyboard mappings
	void es_key_tabs(bool isEditable, bool player2, bool player3, bool player4, void* out,
	    void (*add)(void* out, EsRowLabel label, EsText id, bool isFirst));

	// The columns of a row of the keyboard mappings
	struct EsKeyEntryLayout
	{
		bool hasCombinations;
		float iconMaxWidth;
		float iconMaxHeight;
		float iconPercent;
		float spacerPercent;
		int32_t titleColumn;
		float titlePercent;
		float targetsPercent;
		float rowHeight;
	};
	EsKeyEntryLayout es_key_entry_layout(float textHeight, bool hasCombinations, float windowWidth);

	// The size and the place of the keyboard mappings page
	struct EsKeyPage
	{
		float width;
		float height;
		float x;
		float y;
		float windowWidth;
	};
	EsKeyPage es_key_page(float screenWidth, float screenHeight, bool fullScreen);
	struct EsKeyPageRows
	{
		float title;
		float subtitle;
		float spacing;
		float first;
		float tabs;
		float buttons;
	};
	EsKeyPageRows es_key_page_rows(float screenHeight, float sizeHeight, float titleHeight, float subtitleHeight, bool hasTabs, float buttonsHeight);

	enum class EsKeyMouseRow : uint8_t
	{
		Hidden,
		Choice,
		Text,
	};
	EsKeyMouseRow es_key_mouse_row(bool isEditable, EsText stick);
	void es_key_mouse_choices(EsText stick, void* out, void (*add)(void* out, EsRowLabel label, EsText value, bool isChosen));
	EsRowLabel es_key_mouse_text(EsText stick);

	enum class EsKeyHelpAction : uint8_t
	{
		Back,
		Save,
		Delete,
		EditDescription,
	};
	void es_key_help_actions(bool hasSelection, void* out, void (*add)(void* out, EsKeyHelpAction action));
	bool es_key_starts_combinations(size_t buttons, bool isEditable, bool hasCombinations);
}

#endif   // ES_RUST_UI_MORE_H
