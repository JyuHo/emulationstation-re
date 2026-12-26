#pragma once
#ifndef ES_RUST_GRID_H
#define ES_RUST_GRID_H

// Part of es_rust.h: the grids of pictures (es-utils/src/grid_widget.rs).

#include "es_rust_component.h"
#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>

extern "C"
{
	// Where a grid keeps the tile that is selected, as CenterSelection
	enum EsGridCenter : uint8_t
	{
		ES_GRID_FULL,      // always in the middle
		ES_GRID_PARTIAL,   // in the middle, but at the ends of the grid
		ES_GRID_NEVER
	};
	enum EsGridKey : uint8_t
	{
		ES_GRID_UP,
		ES_GRID_DOWN,
		ES_GRID_LEFT,
		ES_GRID_RIGHT,
		ES_GRID_PAGE_UP,
		ES_GRID_PAGE_DOWN
	};
	enum EsGridMove : uint8_t
	{
		ES_GRID_STAYS,
		ES_GRID_MOVED,    // it is already there
		ES_GRID_SLIDES,   // it goes there with an animation
	};
	enum EsGridDragged : uint8_t
	{
		ES_GRID_DRAGS_NOTHING,
		ES_GRID_DRAGS_BAND,
		ES_GRID_DRAGS_ALL
	};
	enum EsGridNeed : uint8_t
	{
		ES_GRID_HIDDEN,
		ES_GRID_SHOWN,
		ES_GRID_TWICE   // also at another place, in a grid whose end is followed by its start
	};

	// What the theme asks for
	struct EsGridOptions
	{
		float padding[4];   // left, top, right and bottom
		float margin[2];
		float tile[2];     // the size that is asked, then the one that is found
		float layout[2];   // the columns and the rows, or 0 to have those that tile leaves room for
		float title;       // the height of the title of a group
		float spacing;     // between a group and the next title
		EsGridCenter center;
		bool isVertical;
		bool isLoop;
		bool hasGroups;   // asked: es_grid_has_groups tells if it has them
		bool hasBands;    // each group is a row that scrolls to the side
	};
	struct EsGridNeeded
	{
		int32_t item;
		int32_t place;   // different from the item when it is out of the grid
		EsGridNeed need;
	};
	struct EsGridReleased
	{
		int32_t clicked;   // the tile that was clicked, or -1
		int32_t cursor;    // the tile to select
	};
	struct EsGridGroup
	{
		int32_t first;
		int32_t count;
		float top;   // of the title
		int32_t column;
		float scroll;
	};

	EsGridOptions* es_grid_init(EsComponent* component);                               // makes a grid of it. They do not move as long as it is there
	void es_grid_set_items(EsComponent* grid, int32_t count, int32_t cursor);          // before the other functions, when they may have changed
	void es_grid_measure(EsComponent* grid, int32_t shown[2]);                         // finds the size of the tiles. shown: the columns and the rows on the screen
	void es_grid_restart(EsComponent* grid);                                           // back to the first tile
	float es_grid_camera(EsComponent* grid);
	float es_grid_length(EsComponent* grid);   // how far it can scroll

	// The groups. isSorted: the tiles have changed places
	bool es_grid_has_groups(EsComponent* grid);
	void es_grid_ungroup(EsComponent* grid, bool isSorted);
	size_t es_grid_arrange(EsComponent* grid, EsTexts labels, bool isSorted);                           // labels: the group of each tile, once they are sorted. Returns the number of groups
	EsGridGroup es_grid_group(EsComponent* grid, size_t group, EsText* label);                          // label: valid until they are arranged again
	void es_grid_titles(EsComponent* grid, void* out, void (*add)(void* out, size_t group));            // the groups whose title is on the screen

	// The tiles
	void es_grid_prepare(EsComponent* grid, void* out, void (*add)(void* out, const EsGridNeeded* tile));   // those to look at
	void es_grid_place(EsComponent* grid, int32_t place, float out[2]);                                     // the middle of a tile
	float es_grid_band_scroll(EsComponent* grid, float middle);                                             // where the band of a tile is, from the middle of the tile

	// The moves
	int32_t es_grid_press_key(EsComponent* grid, EsGridKey key);    // how much the list has to move
	void es_grid_release_keys(EsComponent* grid);
	int32_t es_grid_step(EsComponent* grid, int32_t last);          // the tile to select once the list has moved from this one
	void es_grid_select(EsComponent* grid, int32_t last);           // finds where the grid and the bands go to show the selected tile
	EsGridMove es_grid_aim(EsComponent* grid, bool isAnimated);
	void es_grid_go(EsComponent* grid, float time);                 // time: from 0 to 1
	EsGridMove es_grid_aim_band(EsComponent* grid, bool isAnimated);
	void es_grid_go_band(EsComponent* grid, float time);
	void es_grid_realign(EsComponent* grid);                        // to have the selected tile in the middle again

	// The mouse
	int32_t es_grid_wheel(EsComponent* grid, int32_t lines);   // the tile to select when it changes, or -1
	int32_t es_grid_middle(EsComponent* grid);                 // the tile in the middle when it is not the selected one, or -1
	void es_grid_press(EsComponent* grid, int32_t x, int32_t y, int32_t item, bool isHeld);   // item: the tile that a click would start, or -1. isHeld: the mouse is on a tile
	bool es_grid_hold(EsComponent* grid, int32_t elapsed);                                     // true for a long click
	EsGridDragged es_grid_drag(EsComponent* grid, int32_t x, int32_t y);
	EsGridReleased es_grid_release(EsComponent* grid);

	// The order of the tiles
	struct EsGridTile
	{
		EsText group;
		EsText value;
		int32_t added;   // its place when it was added
	};
	struct EsGridTiles
	{
		const EsGridTile* items;
		size_t count;
	};
	struct EsGridOrder
	{
		bool hasGroups;
		bool byLabel;   // the groups are in the order of their first tile otherwise
		EsTexts first;
		EsTexts last;
		bool hasValues;
		bool isDescending;
	};
	bool es_grid_sort(EsGridTiles tiles, const EsGridOrder* order, int32_t* out);   // false if they already are sorted
}

#endif   // ES_RUST_GRID_H
