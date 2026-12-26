#pragma once
#ifndef ES_RUST_TABLE_H
#define ES_RUST_TABLE_H

// Part of es_rust.h: the tables of components (table.rs) and the rows of the menus (menu_row.rs).

#include "es_rust_component.h"

#include <cstddef>
#include <cstdint>

extern "C"
{
	// The width of a column, or the height of a row
	struct EsLength
	{
		float value;     // 0 to share what the others leave, unless it is in pixels
		bool isPixels;   // a part of the table otherwise
	};
	// What a component takes in a table
	struct EsCell
	{
		int32_t start[2];   // its first column and its first row
		int32_t count[2];   // its columns and its rows
		bool canFocus;
	};
	enum EsTableSide : uint8_t
	{
		ES_TABLE_COLUMN,
		ES_TABLE_ROW
	};
	void es_table_init(EsComponent* component, const int32_t count[2]);   // makes a table of it, with these columns and rows
	void es_table_set_length(EsComponent* table, EsTableSide side, int32_t index, EsLength length);
	float es_table_length(EsComponent* table, EsTableSide side, int32_t index);                      // in pixels, 0 out of the table
	bool es_table_add(EsComponent* table, const EsCell* cell, uint32_t sides, uint8_t update);      // GridFlags::Border and UpdateType. True if it takes the focus
	void es_table_remove(EsComponent* table, size_t cell);
	void es_table_area(EsComponent* table, size_t cell, float out[4]);   // left, top, width and height
	void es_table_start(EsComponent* table, size_t cell, int32_t out[2]);
	int32_t es_table_find(EsComponent* table, int32_t x, int32_t y);   // the cell that is there, -1 for none
	void es_table_cursor(EsComponent* table, int32_t out[2]);
	void es_table_set_cursor(EsComponent* table, const int32_t place[2]);
	bool es_table_is_on_cell(EsComponent* table);                                       // the cursor is on something that can have the focus
	bool es_table_next(EsComponent* table, const int32_t* by, int32_t out[2]);          // the next one that can. null: the first one of the table
	bool es_table_is_updated(EsComponent* table, size_t cell);
	void es_table_update_lines(EsComponent* table, uint32_t color, bool isAll);         // all: around all the cells, to see where they are
	void es_table_place(const float cell[4], const float size[2], const float* origin, float out[2]);   // of a component in its cell. origin: only for a picture

	// A row of a menu, whose items go from left to right, or a tab, whose items go from top to bottom
	struct EsMenuItem
	{
		float size[2];
		bool isStretched;   // it takes its share of what the others leave
	};
	struct EsMenuItems
	{
		const EsMenuItem* items;
		size_t count;
	};
	struct EsMenuRow
	{
		bool isSelectable;
	};
	struct EsMenuRows
	{
		const EsMenuRow* items;
		size_t count;
	};
	float es_menu_row_share(EsMenuItems items, bool isColumn, float total);                                               // the length of each stretched item
	void es_menu_row_place(EsMenuItems items, bool isColumn, float start, float row, float thickness, float (*out)[2]);   // in the middle of the row
	int32_t es_menu_selectable(EsMenuRows rows, int32_t cursor, int32_t by, int32_t current);                             // the first one from cursor, or current
}

#endif   // ES_RUST_TABLE_H
