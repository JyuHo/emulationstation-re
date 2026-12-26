#pragma once
#ifndef ES_RUST_CAROUSEL_H
#define ES_RUST_CAROUSEL_H

// Part of es_rust.h: the logos of a carousel (es-utils/src/carousel_logos.rs).

#include <cstdint>

enum class EsCarouselSide : uint8_t
{
	Start,   // left or top
	Center,
	End,
};

extern "C"
{
	// The places to draw. They can be before the start of the list or after its end
	struct EsCarouselRange
	{
		int32_t first;
		int32_t last;
	};
	EsCarouselRange es_carousel_range(float camera, int32_t shown, int32_t count, int32_t velocity);

	struct EsCarousel
	{
		float size[2];
		float logo[2];
		float place[2];   // chosen by the theme, less than 0 if it is not
		float camera;     // the item that is in the middle, between two of them while the carousel moves
		float scale;      // of the selected logo
		float scaledSpacing;
		float rotation;   // in degrees, from a logo to the next one of a wheel
		float minOpacity;
		int32_t shown;
		int32_t cursor;
		int32_t count;
		uint8_t kind;          // CarouselType of CarouselComponent.h
		EsCarouselSide side;   // across the carousel
	};
	struct EsCarouselLogo
	{
		int32_t item;
		float x;
		float y;
		float scale;
		float rotation;   // in degrees
		uint8_t opacity;
	};
	// Gives the logos in the order to draw them: the selected one is above the others
	void es_carousel_logos(const EsCarousel* carousel, EsCarouselRange range, void* out, void (*add)(void* out, const EsCarouselLogo* logo));
}

#endif   // ES_RUST_CAROUSEL_H
