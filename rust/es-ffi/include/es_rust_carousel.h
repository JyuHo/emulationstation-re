#pragma once
#ifndef ES_RUST_CAROUSEL_H
#define ES_RUST_CAROUSEL_H

// Part of es_rust.h: the carousels (es-utils/src/carousel_widget.rs).

#include "es_rust_component.h"

#include <cstdint>

enum class EsCarouselSide : uint8_t
{
	Start,   // left or top
	Center,
	End,
};

extern "C"
{
	// What the theme asks for
	struct EsCarouselOptions
	{
		float logo[2];
		float place[2];   // less than 0 if the theme does not choose it
		float scale;      // of the selected logo
		float scaledSpacing;
		float rotation;   // in degrees, from a logo to the next one of a wheel
		float minOpacity;
		int32_t shown;
		uint32_t color;   // behind the logos
		uint32_t colorEnd;
		bool isHorizontal;     // from color to colorEnd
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
	EsCarouselOptions* es_carousel_init(EsComponent* component);   // makes a carousel of it. They do not move as long as it is there
	// Before the other functions, when they may have changed. velocity: how fast it goes, and in which direction
	void es_carousel_set_items(EsComponent* carousel, int32_t count, int32_t cursor, int32_t velocity);
	float es_carousel_camera(EsComponent* carousel);   // the item that is in the middle, between two of them while the carousel moves
	void es_carousel_set_camera(EsComponent* carousel, float camera);
	void es_carousel_seen(EsComponent* carousel, int32_t out[2]);                                                // the first item that is seen, and how many follow it
	void es_carousel_prepared(EsComponent* carousel, void* out, void (*add)(void* out, int32_t item));           // whose logos will soon be seen
	void es_carousel_logos(EsComponent* carousel, void* out, void (*add)(void* out, const EsCarouselLogo* logo));   // in the order to draw them: the selected one is above the others
	void es_carousel_aim(EsComponent* carousel);                                                                 // gets ready to go to the selected item
	void es_carousel_go(EsComponent* carousel, float time, bool slides);                                         // time: from 0 to 1. At once when it does not slide
	void es_carousel_press(EsComponent* carousel, int32_t x, int32_t y);
	bool es_carousel_release(EsComponent* carousel);                      // true: a click
	int32_t es_carousel_drag(EsComponent* carousel, int32_t x, int32_t y);   // the item to select when it changes, or -1
	bool es_carousel_is_away(EsComponent* carousel);                      // not on its selected item, once the mouse has moved it
}

#endif   // ES_RUST_CAROUSEL_H
