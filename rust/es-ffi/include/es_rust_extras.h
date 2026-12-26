#pragma once
#ifndef ES_RUST_EXTRAS_H
#define ES_RUST_EXTRAS_H

// Part of es_rust.h: the pictures and texts of the systems (es-utils/src/system_extras.rs).

#include "es_rust_text.h"

enum class EsExtraKind : uint8_t
{
	Other,
	Picture,   // or a video
	Text,
};

enum class EsExtraShow : uint8_t
{
	No,
	Yes,
	Fade,   // appears or disappears
	FadeAndMove,
};

extern "C"
{
	struct EsExtra
	{
		EsText value;   // the path of a picture, or a text
		EsExtraKind kind;
		bool isOut;   // of the layer that is drawn
		bool isStatic;
		bool isBackground;
		bool isWall;   // a small picture that is repeated over the whole screen
	};
	struct EsExtras
	{
		const EsExtra* items;
		size_t count;
	};
	// When a system takes the place of another. Writes one value for each extra
	void es_extras_fade(EsExtras old, EsExtras cursor, EsExtraShow* showOld, EsExtraShow* showCursor);

	// The areas are the left, the top, the width and the height. "place": where the view of the system is
	void es_extras_area(const float* place, const float* size, const int32_t* screen, bool isHorizontal, int32_t* area);
	// Whether an extra that does not move with its system is seen. "area" becomes the part that is, if it is not whole
	bool es_extras_seen(const float* place, const int32_t* screen, int32_t* area, bool* isPart);
}

#endif   // ES_RUST_EXTRAS_H
