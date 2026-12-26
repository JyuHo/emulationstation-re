#pragma once
#ifndef ES_RUST_WIDGET_H
#define ES_RUST_WIDGET_H

// Part of es_rust.h: the components that are written in Rust only (es-utils/src/widget.rs).

#include "es_rust_component.h"

extern "C"
{
	// What they draw on. The areas start from the last matrix: x, y, width and height
	struct EsCanvas
	{
		void* context;   // given back to each function
		void (*screen)(void* context, float out[2]);
		bool (*shows)(void* context, const float transform[16], const float size[2]);
		void (*setMatrix)(void* context, const float matrix[16]);
		void (*rect)(void* context, const float area[4], uint32_t color);
		void (*roundRect)(void* context, const float area[4], float radius, uint32_t color);
	};
	void es_widget_update(EsComponent* component, int32_t elapsed);   // in milliseconds
	void es_widget_render(EsComponent* component, const float parent[16], const EsCanvas* canvas);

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
