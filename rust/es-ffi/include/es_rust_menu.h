#pragma once
#ifndef ES_RUST_MENU_H
#define ES_RUST_MENU_H

// Part of es_rust.h: the size of a menu, with its title, its rows and its buttons (es-utils/src/menu_layout.rs).

#include "es_rust_render.h"
#include "es_rust_text.h"

extern "C"
{
	struct EsMenuScreen
	{
		int32_t width;
		int32_t height;
	};
	float es_menu_title(EsMenuScreen screen, float letters, const float* subtitle);   // "subtitle": its height, can be null
	float es_menu_title_part(EsMenuScreen screen, float letters, float subtitle);     // of the title that is above the subtitle
	float es_menu_width(EsMenuScreen screen);
	float es_menu_no_buttons(EsMenuScreen screen, float text);   // the room for the buttons of a menu that has none

	// The heights of what is around the rows
	struct EsMenuAround
	{
		float title;
		float tabs;
		float buttons;
		float most;   // for the whole menu, 0 for the usual part of the screen
	};
	void es_menu_size(EsMenuScreen screen, const EsMenuAround* around, EsNumbers rows, float (*size)[2]);

	struct EsMenuButtons
	{
		float size[2];
		float width;    // of each button of a column
		float shadow;   // the part of the height that is left for the shadow of a row
	};
	EsMenuButtons es_menu_button_row(EsMenuScreen screen, EsNumbers widths, float height, float* parts);   // "parts": of the width, for each button
	EsMenuButtons es_menu_button_column(EsMenuScreen screen, EsNumbers widths, float height);

	// For an icon that the theme does not have: its picture, or else a letter. They can be empty
	EsText es_menu_icon_file(EsText name);
	EsText es_menu_icon_letter(EsText name);
}

#endif   // ES_RUST_MENU_H
