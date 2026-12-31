#pragma once
#ifndef ES_RUST_PANEL_H
#define ES_RUST_PANEL_H

// Part of es_rust.h: the panel shown over a game, the memory it tells, and the order of two lists.

#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>

extern "C"
{
	// What the panel shows, and the heights of its fonts (es-utils/src/side_panel.rs)
	struct EsPanelContent
	{
		float screen[2];
		float titleFont;
		float gameFont;
		float hintFont;
		float rowFont;
		float memoryFont;
		float saveFont;
		float shortcutFont;
		int32_t hintLines;
		int32_t rows;   // of the page, 1 at least
		int32_t shortcuts;
		int32_t firstShortcut;   // that is seen
		uint8_t page;            // Page of GuiControlCenter.h
		bool hasGame;
		bool hasRam;
		bool hasVram;
	};
	// All in pixels, from the top left of the screen
	struct EsPanelLayout
	{
		float width;
		float padding;
		float titleHeight;
		float gameHeight;
		float hintHeight;
		float headerHeight;   // with their margins
		float footerHeight;
		float rowsY;
		float rowHeight;
		float textHeight;   // of the texts of the main page
		float thumb[2];
		float saveX;   // beside the thumbnail
		float saveWidth;
		float saveHeight;
		float shortcutHeight;
		float shortcutLabelHeight;
		float icon;      // the side of a button
		float iconGap;   // between two buttons
		int32_t firstShortcut;
		int32_t seenShortcuts;
		float memoryY;
		float memoryHeight;
		float vramY;
	};
	EsPanelLayout es_side_panel_layout(const EsPanelContent* content);

	struct EsMemory
	{
		double total;   // in gigabytes. 0 if it is not known
		double used;
		int32_t percent;
	};
	EsMemory es_memory_of_machine();
	EsMemory es_memory_of_cards();    // of the graphics card that has the most
	EsMemory es_memory_of_nvidia();   // slow: it starts a program
	void es_memory_text(const EsMemory* memory, void* out, EsAppend append);
	// What the controls of the panel place (es-utils/src/side_panel.rs)
	struct EsPanelRect
	{
		float x;
		float y;
		float width;
		float height;
	};
	struct EsPanelRowPlace
	{
		EsPanelRect label;
		EsPanelRect value;
	};
	struct EsPanelSaveRowPlace
	{
		EsPanelRect text;
		float thumbX;
		float thumbY;
		float thumbWidth;
		float thumbHeight;
	};
	EsPanelRect es_side_panel_header_title(const EsPanelLayout* layout);
	EsPanelRect es_side_panel_header_game(const EsPanelLayout* layout);
	EsPanelRect es_side_panel_header_hint(const EsPanelLayout* layout, float screenHeight);
	EsPanelRect es_side_panel_empty_save(const EsPanelLayout* layout);
	EsPanelRowPlace es_side_panel_main_row(const EsPanelLayout* layout, int32_t at, bool isVolume, float labelShare);
	EsPanelSaveRowPlace es_side_panel_save_row(const EsPanelLayout* layout, int32_t seen);
	EsPanelRect es_side_panel_shortcut_button(const EsPanelLayout* layout, int32_t seen, size_t button);
	EsPanelRect es_side_panel_shortcut_label(const EsPanelLayout* layout, int32_t seen, size_t buttons);
	EsPanelRowPlace es_side_panel_memory_row(const EsPanelLayout* layout, float y);

}

#endif   // ES_RUST_PANEL_H
