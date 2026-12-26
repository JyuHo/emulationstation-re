#pragma once
#ifndef ES_RUST_BARS_H
#define ES_RUST_BARS_H

// Part of es_rust.h: the bars at the bottom of the screen (es-utils/src/status_bars.rs).

#include <cstddef>
#include <cstdint>

extern "C"
{
	// The help: one prompt takes four columns of the grid
	struct EsHelpWidths
	{
		float icon;
		float text;
	};
	struct EsHelpWidthsList
	{
		const EsHelpWidths* items;
		size_t count;
	};
	struct EsHelpColumns
	{
		size_t prompt;   // its place in the list
		size_t icon;     // the columns
		size_t text;
		float widths[4];   // as parts of the width of the bar
	};
	// Gives the prompts that have room, from the left of the screen, and returns the width of the bar. "clock" is the
	// width that the clock takes, 0 without one
	float es_help_place(EsHelpWidthsList prompts, float screen, float clock, bool isRtl, void* out, void (*add)(void* out, const EsHelpColumns* prompt));
	ptrdiff_t es_help_prompt_at(size_t place, size_t shown, bool isRtl);   // -1 if there is none

	// The pads, the guns, the network and the battery
	struct EsStatusItem
	{
		float text;        // the width of the one after the picture, less than 0 without one
		bool hasPicture;   // else a shape
	};
	struct EsStatusItems
	{
		const EsStatusItem* items;
		size_t count;
	};
	struct EsStatusPlace
	{
		float picture;
		float text;
	};
	// "side" is an Alignment of Font.h
	void es_status_place(EsStatusItems items, const float* size, float spacing, uint8_t side, void* out, void (*add)(void* out, const EsStatusPlace* place));
	// Writes left, top, right and bottom. False if there is nothing to draw
	bool es_status_picture(float x, const float* size, const float* pixels, float* corners);
}

#endif   // ES_RUST_BARS_H
