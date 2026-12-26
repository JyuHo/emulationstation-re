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

	// The view of the systems, with the pictures and texts of each one: its extras
	enum EsSystemsTransition : uint8_t
	{
		ES_SYSTEMS_FADE,
		ES_SYSTEMS_FADE_AND_SLIDE,
		ES_SYSTEMS_SLIDE,
		ES_SYSTEMS_INSTANT
	};
	struct EsSystemsMove
	{
		float from;
		float to;   // as es_carousel_nearest gives it
		float count;
		EsSystemsTransition transition;
		bool movesCarousel;
	};
	struct EsSystemsPlace
	{
		float carousel;
		float extras;
		float fade;    // how much the old extras are still there, from 1 to 0
		float shift;   // how far the new extras still are from their place, from 1 to 0
	};
	EsSystemsTransition es_systems_transition(EsText chosen, EsText byTheme);
	EsSystemsPlace es_systems_place(const EsSystemsMove* move, float time);   // time: from 0 to 1
	float es_systems_duration(const EsSystemsMove* move, float asked);
	float es_systems_shift(int32_t old, int32_t cursor, int32_t count, float shift);                                     // for a view of one
	size_t es_systems_visible(float extras, int32_t cursor, int32_t fading, int32_t count, int32_t out[4]);              // the systems whose extras can be seen
	void es_systems_neighbours(int32_t cursor, int32_t count, int32_t out[5], bool isNext[5]);                           // the closest ones last
	size_t es_systems_to_group(EsTexts groups, size_t cursor, bool isForward);                                           // groups: the one of each system
}

#endif   // ES_RUST_LIST_H
