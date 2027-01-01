#pragma once
#ifndef ES_RUST_CAROUSEL_COMPONENT_H
#define ES_RUST_CAROUSEL_COMPONENT_H

// Part of es_rust.h: the remaining rules of CarouselComponent and CarouselItemTemplate
// (es-utils/src/carousel_component.rs).

#include "es_rust_carousel.h"
#include "es_rust_text.h"

// What a pressed or released input does in a carousel
enum class EsCarouselComponentInput : uint8_t
{
	None,
	Stop,
	Previous,
	Next,
	PreviousPage,
	NextPage,
};

// What the carousel asks of the logos of its entries
enum class EsCarouselLogoCall : uint8_t
{
	Has,
	Select,
	Deselect,
	Start,
};

// The text fields of the theme that the carousel keeps itself
enum class EsCarouselThemeText : uint8_t
{
	ScrollSound,
	DefaultTransition,
};

extern "C"
{
	// The theme values of the carousel that are not in EsCarouselOptions
	struct EsCarouselComponentThemeState
	{
		float rotationOrigin[2];
		uint8_t alignment;   // Alignment of Font.h
		float transitionSpeed;
		uint8_t imageSource;   // CarouselImageSource of CarouselComponent.h
	};

	struct EsCarouselComponentInputKeys
	{
		bool up;
		bool down;
		bool left;
		bool right;
		bool l2;
		bool r2;
		bool pageUp;       // isMappedLike("pageup")
		bool pageDown;     // isMappedLike("pagedown")
		bool pageUpTo;     // isMappedTo("pageup")
		bool pageDownTo;   // isMappedTo("pagedown")
	};

	struct EsCarouselLogoCalls
	{
		void* context;
		bool (*call)(void* context, EsCarouselLogoCall call, int32_t index, EsText name);
	};

	typedef bool (*EsCarouselThemeHas)(void* element, EsText name);
	typedef float (*EsCarouselThemeFloat)(void* element, EsText name);
	typedef uint32_t (*EsCarouselThemeUint)(void* element, EsText name);
	typedef void (*EsCarouselThemePair)(void* element, EsText name, float out[2]);
	typedef void (*EsCarouselThemeTextGet)(void* element, EsText name, void* out, EsAppend append);
	typedef void (*EsCarouselThemeTextSet)(void* owner, EsCarouselThemeText field, EsText value);

	// Where the theme values come from
	struct EsCarouselThemeHost
	{
		void* element;
		void* owner;
		EsCarouselThemeHas has;
		EsCarouselThemeFloat getFloat;
		EsCarouselThemeUint getUint;
		EsCarouselThemePair getPair;
		EsCarouselThemeTextGet getText;
		EsCarouselThemeTextSet setText;
	};

	bool es_carousel_component_is_wheel(uint8_t kind);
	bool es_carousel_component_is_vertical(uint8_t kind);
	bool es_carousel_component_is_horizontal(uint8_t kind);
	bool es_carousel_component_valid_index(int32_t index, int32_t count);
	void es_carousel_component_default_logo_size(float width, float height, float out[2]);
	void es_carousel_component_default_rotation_origin(float out[2]);
	float es_carousel_component_default_transition_speed();
	void es_carousel_component_text_alignment(bool vertical, uint8_t alignment, uint8_t out[2]);
	float es_carousel_component_template_font_size(int32_t fontSize, int32_t screenWidth, int32_t screenHeight);
	EsCarouselComponentInput es_carousel_component_input(uint8_t kind, bool pressed, const EsCarouselComponentInputKeys* keys);
	bool es_carousel_component_logo_is_linear(uint8_t source);
	bool es_carousel_component_logo_has_storyboard_property(void* context, EsText property,
	    bool (*exists)(void* context, EsText name, EsText property));
	bool es_carousel_component_seen_cursor(int32_t start, int32_t visible, int32_t count, int32_t cursor);
	void es_carousel_component_template_name(EsText name, EsTexts expressions, void* out, EsAppend append);
	void es_carousel_component_apply_theme(EsCarouselOptions* options, EsText view, const float ownSize[2], const int32_t screen[2],
	    const EsCarouselThemeHost* host, EsCarouselComponentThemeState* state);
	void es_carousel_component_show_storyboards(int32_t count, int32_t cursor, const EsCarouselLogoCalls* calls);
	void es_carousel_component_cursor_storyboards(int32_t count, int32_t oldCursor, int32_t cursor, const EsCarouselLogoCalls* calls);
}

#endif   // ES_RUST_CAROUSEL_COMPONENT_H
