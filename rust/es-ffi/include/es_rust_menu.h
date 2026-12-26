#pragma once
#ifndef ES_RUST_MENU_H
#define ES_RUST_MENU_H

// Part of es_rust.h: the base of the menus (es-utils/src/menu_widget.rs), and the size of its parts (menu_layout.rs).

#include "es_rust_component.h"
#include "es_rust_render.h"
#include "es_rust_text.h"

extern "C"
{
	struct EsMenuScreen
	{
		int32_t width;
		int32_t height;
	};
	// What a menu is made of, measured by C++
	struct EsMenuParts
	{
		EsMenuScreen screen;
		float letters;   // the height of those of the title
		float subtitle;
		float tabs;
		float buttons;
		float text;   // the height of a line
		bool hasSubtitle;
		bool hasTabs;
		bool hasButtons;
		bool isFullScreen;   // on the small screens, a menu takes all of it
	};
	enum EsMenuPicture : uint8_t
	{
		ES_MENU_NO_PICTURE,
		ES_MENU_PICTURE_BESIDE,   // the title
		ES_MENU_PICTURE_INSTEAD
	};
	struct EsMenuRows   // around the list
	{
		float title;
		float tabs;
		float buttons;
	};
	struct EsMenuHeader
	{
		float columns[2];   // the parts of the text and of the picture
		float picture[2];   // the most that it can take
	};
	void es_menu_init(EsComponent* component);                             // makes a menu of it
	void es_menu_set_parts(EsComponent* menu, const EsMenuParts* parts);   // before the other functions, when they may have changed
	bool es_menu_set_most(EsComponent* menu, float most);                  // the height that it cannot pass, 0 for the usual part of the screen. Returns whether it changes
	bool es_menu_set_tab(EsComponent* menu, int32_t tab);                  // returns whether it changes
	int32_t es_menu_tab(EsComponent* menu);

	void es_menu_size(EsComponent* menu, EsNumbers rows, float (*size)[2]);   // rows: the heights of those of the list
	EsMenuRows es_menu_rows(EsComponent* menu);
	float es_menu_title_part(EsComponent* menu);   // of the title that is above the subtitle
	EsMenuHeader es_menu_header(EsComponent* menu, EsMenuPicture picture);
	void es_menu_picture_place(EsComponent* menu, float (*middle)[2]);   // of the one that is instead of the title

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
