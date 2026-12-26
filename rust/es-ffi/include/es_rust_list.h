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

	// A carousel, whose end is followed by its start
	float es_carousel_nearest(float from, float to, float count);             // where to go for the shortest way
	int32_t es_carousel_ten_further(int32_t cursor, bool isForward, int32_t count);

	// How the view of the systems goes from one to another, see es_rust_systems.h
	enum EsSystemsTransition : uint8_t
	{
		ES_SYSTEMS_FADE,
		ES_SYSTEMS_FADE_AND_SLIDE,
		ES_SYSTEMS_SLIDE,
		ES_SYSTEMS_INSTANT
	};
	EsSystemsTransition es_systems_transition(EsText chosen, EsText byTheme);
}

#endif   // ES_RUST_LIST_H
