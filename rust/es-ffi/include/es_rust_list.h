#pragma once
#ifndef ES_RUST_LIST_H
#define ES_RUST_LIST_H

// The part of es_rust.h for the lists and the carousels, see components/IList.h.

#include "es_rust_text.h"

extern "C"
{
	// How fast a list goes when the button is kept
	enum EsListStyle : uint8_t
	{
		ES_LIST_QUICK,
		ES_LIST_SLOW
	};

	// What it does at its ends
	enum EsListEnds : uint8_t
	{
		ES_LIST_LOOP,
		ES_LIST_PAUSE,   // loops, unless it goes fast or by several rows
		ES_LIST_STOP
	};

	// A list that moves. All is 0 at first
	struct EsListScroll
	{
		int32_t velocity;   // the rows of each move, 0 when it is stopped
		int32_t tier;       // the speed: 0 for the first one
		int32_t tierTime;
		int32_t moveTime;
		uint8_t letters;   // the opacity of the letters shown over a list that goes fast
	};
	void es_list_start(EsListScroll* scroll, int32_t velocity);                                                // stops with 0
	int32_t es_list_update(EsListScroll* scroll, int32_t elapsed, int32_t count, EsListStyle style);           // the number of moves to do
	int32_t es_list_go(EsListScroll* scroll, int32_t cursor, int32_t by, int32_t count, EsListEnds ends);   // the row after a move
	void es_list_letters(EsText name, void* out, EsAppend append);                                             // those to show over the list

	// The rows of a list that have the same height
	struct EsListRows
	{
		int32_t count;
		float height;
		float seen;   // the height of the list
	};
	void es_list_range(const EsListRows* rows, float camera, int32_t lines, int32_t more, int32_t out[2]);   // the first row to draw, and the one after the last
	float es_list_camera(const EsListRows* rows, int32_t cursor);
	float es_list_camera_of(const float* heights, size_t count, size_t cursor, float start, float seen);   // with rows of any height
	bool es_list_drag(float* camera, int32_t by, float total, float seen);                                 // with the mouse. False if it is entirely seen

	// Where a grid keeps the tile that is selected, as CenterSelection
	enum EsGridCenter : uint8_t
	{
		ES_GRID_FULL,      // always in the middle
		ES_GRID_PARTIAL,   // in the middle, but at the ends of the grid
		ES_GRID_NEVER
	};
	struct EsGridRequest
	{
		float size[2];
		float padding[4];   // left, top, right and bottom
		float margin[2];
		float tile[2];
		float layout[2];   // the columns and the rows, or 0 to have those that tile leaves room for
		bool isVertical;
		bool hasBands;   // each group is a row of its own
		float header;
		float spacing;
	};
	struct EsGrid
	{
		float tile[2];
		float margin[2];
		int32_t count[2];   // the columns and the rows, with those that are prepared
		bool isVertical;
		bool isCut;   // the last row
	};
	EsGrid es_grid_new(const EsGridRequest* request);
	// The first tile of the first line on the screen, once the selection has moved
	int32_t es_grid_start(const EsGrid* grid, int32_t cursor, int32_t last, int32_t start, int32_t count, EsGridCenter center, bool isLoop);
	float es_grid_camera(const EsGrid* grid, int32_t start);
	void es_grid_range(const EsGrid* grid, float camera, int32_t out[2]);   // the first tile to prepare, and the last one
	float es_grid_length(const EsGrid* grid, int32_t count);                // how far it can scroll
	float es_grid_turn(const EsGrid* grid, int32_t count);                  // the same, for a grid whose end is followed by its start
	int32_t es_grid_middle(const EsGrid* grid, float camera);
	float es_grid_drag(const EsGrid* grid, float camera, int32_t by, float length, EsGridCenter center, bool isLoop);
	int32_t es_grid_wheel(const EsGrid* grid, int32_t cursor, int32_t lines, int32_t count, bool isLoop);
	int32_t es_grid_inside(int32_t tile, int32_t count, bool isLoop);
	void es_grid_cell(const EsGrid* grid, int32_t tile, int32_t count, int32_t out[2]);   // its column and its row
	int32_t es_grid_looped(const EsGrid* grid, int32_t place, int32_t count);             // the tile of a place that can be out of the grid, -1 for none

	// A carousel, whose end is followed by its start
	struct EsCarouselDrag
	{
		int32_t by;   // in pixels
		float length;
		int32_t shown;   // the number of items on the screen
		bool isWheel;
	};
	float es_carousel_nearest(float from, float to, float count);             // where to go for the shortest way
	float es_carousel_slide(float from, float to, float count, float time);   // time: from 0 to 1
	int32_t es_carousel_ten_further(int32_t cursor, bool isForward, int32_t count);
	int32_t es_carousel_drag(const EsCarouselDrag* drag, float* place, int32_t count);   // gives the item
}

#endif   // ES_RUST_LIST_H
