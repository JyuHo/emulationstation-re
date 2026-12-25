#pragma once
#ifndef ES_RUST_TABLE_H
#define ES_RUST_TABLE_H

// Part of es_rust.h: the tables of components (table.rs) and the rows of the menus (menu_row.rs).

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
	struct EsLengths
	{
		const EsLength* items;
		size_t count;
	};
	// What a component takes in a table
	struct EsCell
	{
		int32_t start[2];   // its first column and its first row
		int32_t count[2];   // its columns and its rows
		bool canFocus;
	};
	struct EsCells
	{
		const EsCell* items;
		size_t count;
	};
	float es_table_length(EsLengths lengths, float total, int32_t index);                                           // 0 out of the table
	void es_table_area(const EsCell* cell, EsLengths columns, EsLengths rows, const float size[2], float out[4]);   // left, top, width and height
	int32_t es_table_find(EsCells cells, int32_t x, int32_t y);                                                     // -1 for none
	bool es_table_go(EsCells cells, const int32_t table[2], const int32_t by[2], int32_t cursor[2]);                // to the next cell that can have the focus
	int32_t es_table_borders(const float area[4], uint32_t sides, float out[4][4]);                                 // sides: GridFlags::Border. Gives the start and the end of each line, and returns their number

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
