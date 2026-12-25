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
