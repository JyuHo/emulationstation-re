#pragma once
#ifndef ES_RUST_PANEL_DRAWING_H
#define ES_RUST_PANEL_DRAWING_H

// Part of es_rust.h: what is drawn in the panel shown over a game (es-utils/src/side_panel_drawing.rs).

#include "es_rust_panel.h"

extern "C"
{
	// A rectangle, that goes from the top color to the bottom one. The radius is 0 for right corners
	struct EsPanelShape
	{
		float place[2];
		float size[2];
		float radius;
		uint32_t top;
		uint32_t bottom;
	};
	struct EsPanelState
	{
		float height;
		uint32_t selector;   // the bar behind the selected row, then its text
		uint32_t selected;
		uint32_t warning;
		int32_t selectedRow;   // from the first row that is seen. Less than 0: there is none
		int32_t volumeRow;
		int32_t volume;   // in percent, and less than 0 if they are not known
		int32_t ram;
		int32_t vram;
		int32_t saves;     // that are seen
		bool hasNewSave;   // the first of them makes a new one
		bool isDeleting;   // ES asks if a save is to be deleted
		uint8_t page;      // Page of GuiControlCenter.h
	};
	struct EsPanelButtons
	{
		const uint32_t* items;   // how many buttons each shortcut has, for those that are seen
		size_t count;
	};
	typedef void (*EsDrawPanelShape)(const EsPanelShape* shape);
	void es_side_panel_under(const EsPanelLayout* layout, const EsPanelState* state, EsPanelButtons buttons, EsDrawPanelShape draw);
	void es_side_panel_over(const EsPanelLayout* layout, const EsPanelState* state, EsDrawPanelShape draw);   // after the pictures
}

#endif   // ES_RUST_PANEL_DRAWING_H
