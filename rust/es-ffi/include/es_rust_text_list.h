#pragma once
#ifndef ES_RUST_TEXT_LIST_H
#define ES_RUST_TEXT_LIST_H

// The list of the games or of the systems, written as texts (es-utils/src/text_list.rs)

#include "es_rust_widget.h"

extern "C"
{
	// What the theme asks for
	struct EsTextListOptions
	{
		uint32_t colors[2];   // a row has one of them
		uint32_t selected;    // 0: the same as the other rows
		uint32_t extra;       // of the end of the text, for its own color
		uint32_t extraSelected;
		uint32_t selector;
		uint32_t selectorEnd;
		float selectorHeight;
		float selectorTop;   // from the top of the row
		float margin;
		float lineSpacing;
		float letters;      // the height of the letters of the font
		int32_t lines;      // how many rows are seen. Not over 0: it depends on the font
		int8_t alignment;   // -1 for the left, 0 for the middle and 1 for the right
		bool hasExtra;
		bool hasExtraSelected;
		bool isHorizontal;   // from selector to selectorEnd
		bool hasTemplates;   // the theme says how to draw a row
		bool isPointed;      // shows where the list is
	};
	// How the text of a row is drawn
	struct EsRowText
	{
		uint32_t color;
		uint32_t extra;   // only with hasExtra
		float place[2];
		float again;   // where it is drawn again, when its start follows its end
		bool hasExtra;
		bool isRepeated;
	};
	EsTextListOptions* es_text_list_init(EsComponent* component);                  // makes a list of it. They do not move as long as it is there
	void es_text_list_set_rows(EsComponent* list, size_t count, int32_t cursor);   // before the other functions, when they may have changed
	float es_text_list_row_height(EsComponent* list);
	void es_text_list_follow(EsComponent* list);   // puts the selected row in the middle
	float es_text_list_camera(EsComponent* list);
	void es_text_list_set_camera(EsComponent* list, float camera);
	void es_text_list_seen(EsComponent* list, int32_t out[2]);   // the first row to draw, and the one after the last
	float es_text_list_top(EsComponent* list, size_t row);       // where a row that is seen starts
	void es_text_list_stop_text(EsComponent* list);              // once the cursor has moved, or the list is shown again
	// The text of the selected row, when it is too long. letters: the width of the letters of the font
	void es_text_list_move_text(EsComponent* list, int32_t elapsed, float length, float letters);
	void es_text_list_text(EsComponent* list, size_t row, const float size[2], uint32_t color, EsRowText* out);               // color: its number
	void es_text_list_draw_bar(EsComponent* list, size_t row, const float place[16], const EsWidgetCanvas* canvas);           // behind the text, if it has one
	void es_text_list_point(EsComponent* list, void* context, bool (*isUnder)(void* context, const float area[4]));           // as es_strip_point
	int32_t es_text_list_press(EsComponent* list, int32_t y);                                                                 // the row to select, or -1
	bool es_text_list_release(EsComponent* list);                                                                             // true: a click on the row that was already selected
	void es_text_list_drag(EsComponent* list, int32_t y);
	void es_text_list_stop_press(EsComponent* list);              // the button is not kept any more on its row
	bool es_text_list_is_kept(EsComponent* list, int32_t elapsed);   // true: long enough
}

#endif   // ES_RUST_TEXT_LIST_H
