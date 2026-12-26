#pragma once
#ifndef ES_RUST_STRIP_H
#define ES_RUST_STRIP_H

// Part of es_rust.h: the rows of a menu, or its tabs (menu_strip.rs).

#include "es_rust_widget.h"

extern "C"
{
	struct EsStripRow
	{
		float length;   // its height, or the width of a tab
		bool isSelectable;
		bool isGroup;
	};
	struct EsStripRows
	{
		const EsStripRow* items;
		size_t count;
	};
	struct EsStripStyle
	{
		uint32_t selector;
		uint32_t selectorEnd;
		uint32_t background;
		uint32_t separator;
		uint32_t groupSeparator;
		bool isHorizontal;   // from selector to selectorEnd
	};
	enum EsRowLook : uint8_t
	{
		ES_ROW_NORMAL,
		ES_ROW_SELECTED,
		ES_ROW_GROUP,
		ES_ROW_POINTED
	};
	void es_strip_init(EsComponent* component, bool isTabs);                        // makes rows or tabs of it
	void es_strip_set_rows(EsComponent* strip, EsStripRows rows, int32_t cursor);   // before the other functions, when they may have changed
	void es_strip_set_style(EsComponent* strip, const EsStripStyle* style);
	void es_strip_set_focused(EsComponent* strip, bool isFocused);
	bool es_strip_is_focused(EsComponent* strip);
	void es_strip_set_read_only(EsComponent* strip, bool isReadOnly);
	bool es_strip_is_read_only(EsComponent* strip);
	void es_strip_select(EsComponent* strip);   // once the cursor has moved
	void es_strip_follow(EsComponent* strip);   // moves the rows to show the selected one
	float es_strip_camera(EsComponent* strip);
	void es_strip_set_camera(EsComponent* strip, float camera);
	float es_strip_total(EsComponent* strip);
	int32_t es_strip_selectable(EsComponent* strip, int32_t cursor, int32_t by);   // the first row from cursor, or the selected one
	int32_t es_strip_wheel(EsComponent* strip, int32_t by);                        // the row to select, or -1
	// Finds the row under the mouse, from the areas in the strip: x, y, width and height. null: there is none
	void es_strip_point(EsComponent* strip, void* context, bool (*isUnder)(void* context, const float area[4]));
	int32_t es_strip_press(EsComponent* strip, int32_t y);   // the row to select, or -1
	bool es_strip_release(EsComponent* strip);               // true: a click on the selected row
	void es_strip_drag(EsComponent* strip, int32_t y);
	void es_strip_seen(EsComponent* strip, int32_t out[2]);   // the first row to draw, and the one after the last
	EsRowLook es_strip_look(EsComponent* strip, size_t row, bool showsMouse);
	void es_strip_render_selector(EsComponent* tabs, const float place[16], const EsWidgetCanvas* canvas);   // behind the text of the selected tab
}

#endif   // ES_RUST_STRIP_H
