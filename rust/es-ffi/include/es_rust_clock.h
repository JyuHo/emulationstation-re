#pragma once
#ifndef ES_RUST_CLOCK_H
#define ES_RUST_CLOCK_H

// Part of es_rust.h: the clock at the bottom of the screen (es-utils/src/clock.rs).

#include "es_rust_text.h"

extern "C"
{
	typedef EsDate (*EsClockNow)(void);
	struct EsClockUpdate
	{
		bool visible;
		bool hasText;
	};
	void es_clock_update(int32_t* elapsed, int32_t delta, bool drawClock, bool clock12, EsClockNow now, EsClockUpdate* out, void* textOut, EsAppend append);
}

#endif   // ES_RUST_CLOCK_H
