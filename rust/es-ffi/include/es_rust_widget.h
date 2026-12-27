#pragma once
#ifndef ES_RUST_WIDGET_H
#define ES_RUST_WIDGET_H

// Part of es_rust.h: the components that are written in Rust only (es-utils/src/widget.rs).

#include "es_rust_component.h"

extern "C"
{
	struct EsWidgetVertex
	{
		float place[2];
		float texture[2];
		uint32_t color;
	};
	struct EsRoundArea
	{
		float area[4];
		float radius;
	};

	// How a picture is drawn, besides its corners
	struct EsPictureLook
	{
		float saturation;
		float radius;      // for the shaders that can make the corners round
		EsRoundArea cut;   // what is seen, when the shader cannot do it
		bool isCut;
		bool hasShader;
	};

	enum EsBlend : uint8_t
	{
		ES_BLEND_NORMAL,
		ES_BLEND_ERASE,   // takes the color away from what is behind
		ES_BLEND_ADD
	};
	struct EsRect;

	// What they draw on. The colors are written 0xRRGGBBAA. The areas start from the last matrix: x, y, width and height
	struct EsWidgetCanvas
	{
		void* context;   // given back to each function
		void (*screen)(void* context, float out[2]);
		bool (*shows)(void* context, const float transform[16], const float size[2]);
		void (*setMatrix)(void* context, const float matrix[16]);
		void (*rect)(void* context, const float area[4], uint32_t color);
		void (*roundRect)(void* context, const float area[4], float radius, uint32_t color);
		bool (*hasShaders)(void* context);
		void (*borderedRect)(void* context, const float area[4], const uint32_t colors[2], float border, float radius);   // the inside, then the border
		bool (*bindTexture)(void* context);   // the one of the component
		void (*strip)(void* context, const EsWidgetVertex* vertices, size_t count, bool withShader);
		void (*changeBehind)(void* context, const float transform[16]);   // what is already drawn there
		void (*lines)(void* context, const float (*lines)[4], size_t count, uint32_t color);   // the start and the end of each one
		void (*gradient)(void* context, const float area[4], const uint32_t colors[2], bool isHorizontal, EsBlend blend);
		void (*pushArea)(void* context, EsRect area);   // keeps what follows in this part of the screen
		void (*popArea)(void* context);
		// Only for the pictures and the texts
		void (*picture)(void* context, const EsWidgetVertex vertices[4], const EsPictureLook* look);
		void (*clip)(void* context, bool isOn);   // in the area that the component was given
		void (*outline)(void* context, const float transform[16], const float area[4], bool isTarget);
		const struct EsTextCanvas* text;   // es_rust_label.h
	};
	void es_widget_update(EsComponent* component, int32_t elapsed);   // in milliseconds
	// Gives where it is on the screen. False if its children are not drawn
	bool es_widget_render(EsComponent* component, const float parent[16], const EsWidgetCanvas* canvas, float place[16]);
	void es_widget_render_over(EsComponent* component, const float place[16], const EsWidgetCanvas* canvas);   // once they are

	// What only some kinds of components have
	enum EsWidgetPropertyKind : uint8_t
	{
		ES_WIDGET_NONE,
		ES_WIDGET_COLOR,
		ES_WIDGET_NUMBER,
		ES_WIDGET_PAIR,
		ES_WIDGET_AREA,
		ES_WIDGET_BOOL,
		ES_WIDGET_TEXT
	};
	struct EsWidgetProperty
	{
		EsWidgetPropertyKind kind;
		bool isTrue;
		uint32_t color;
		float numbers[4];   // one for a number, two for a pair
		EsText text;
	};
	// Calls take if the component has it. The text is only valid during the call
	void es_widget_property(const EsComponent* component, EsText name, void* out, void (*take)(void* out, const EsWidgetProperty* property));
	bool es_widget_set_property(EsComponent* component, EsText name, const EsWidgetProperty* value, bool isFromTheme);   // false if it does not have it
	void es_widget_shader(const EsComponent* component, void* out, void (*add)(void* out, EsText name, EsText value));   // what its shader needs

	// The frame of a window or a button (es-utils/src/frame_widget.rs)
	void es_frame_init(EsComponent* component, uint32_t edge, uint32_t center);
	void es_frame_set_edge(EsComponent* frame, uint32_t color);
	void es_frame_set_center(EsComponent* frame, uint32_t color);
	void es_frame_set_corner(EsComponent* frame, const float size[2]);   // in pixels, or a part of the frame up to 1 without a picture of the theme
	void es_frame_set_picture(EsComponent* frame, bool isDefault);
	void es_frame_set_texture(EsComponent* frame, const float size[2]);   // the size of its picture. null: there is none
	void es_frame_animate(EsComponent* frame, uint32_t color);            // the color it goes to and comes back from
	void es_frame_set_time(EsComponent* frame, float time);               // in milliseconds for each way. 0: always the same color
	bool es_frame_is_animated(EsComponent* frame);
	void es_frame_colors(EsComponent* frame, uint32_t out[2]);   // the edge, then the center
	void es_frame_corner(EsComponent* frame, float out[2]);
	// The place and the size of the frame around something
	void es_frame_around(EsComponent* frame, const float size[2], const float position[2], const float more[2], float out[4]);

	void es_rectangle_init(EsComponent* component);   // makes a rectangle of a theme of it (es-utils/src/rectangle.rs)

	// The bar of a list (es-utils/src/scrollbar.rs)
	void es_scrollbar_init(EsComponent* component);   // makes a bar of it
	void es_scrollbar_enable(EsComponent* bar, bool isEnabled);
	bool es_scrollbar_is_enabled(EsComponent* bar);
	void es_scrollbar_set_color(EsComponent* bar, uint32_t color);
	void es_scrollbar_set_thickness(EsComponent* bar, float thickness);   // a part of the screen
	void es_scrollbar_set_corner(EsComponent* bar, float corner);         // a part of the thickness
	void es_scrollbar_set_side(EsComponent* bar, EsText text);            // as the themes write it
	void es_scrollbar_follow(EsComponent* bar, const float list[4], const float screen[2], bool isVertical);
	void es_scrollbar_set_range(EsComponent* bar, float start, float end, float page);
	void es_scrollbar_set_position(EsComponent* bar, float position);   // shows it if the list has moved
	void es_scrollbar_show(EsComponent* bar);
}

#endif   // ES_RUST_WIDGET_H
