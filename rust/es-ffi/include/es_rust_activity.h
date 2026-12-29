#pragma once
#ifndef ES_RUST_ACTIVITY_H
#define ES_RUST_ACTIVITY_H

// Part of es_rust.h: the status strip at the bottom of the screen (es-utils/src/activity_widget.rs).

#include "es_rust_widget.h"

extern "C"
{
	struct EsFont;

	// What the theme and the settings ask of the strip
	struct EsActivitySetup
	{
		float spacing;
		uint32_t colorShift;
		uint8_t side;   // Alignment of Font.h
		bool debugImage;
	};
	// One thing shown in the strip: a pad, a gun, the network or the battery
	struct EsActivityItem
	{
		const EsTexture* picture;   // null: a shape or nothing
		uint32_t color;
		uint8_t shape;   // 0: none, 1: square, 2: round
		EsText text;     // empty when it has none
	};
	struct EsActivityItems
	{
		const EsActivityItem* items;
		size_t count;
	};
	void es_activity_init(EsComponent* component);
	void es_activity_set(EsComponent* component, const EsFont* font, const EsActivitySetup* setup, EsActivityItems items);
}

#endif   // ES_RUST_ACTIVITY_H
