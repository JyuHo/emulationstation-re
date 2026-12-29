#pragma once
#ifndef ES_RUST_SCROLLABLE_H
#define ES_RUST_SCROLLABLE_H

// Part of es_rust.h: the scrolling container (es-utils/src/scrollable.rs).

#include <cstddef>
#include <cstdint>

extern "C"
{
	struct EsScrollable;
	struct EsScrollableChild
	{
		float position[2];
		float size[2];
	};
	struct EsScrollableChildren
	{
		const EsScrollableChild* items;
		size_t count;
	};
	EsScrollable* es_scrollable_new(void);
	void es_scrollable_free(EsScrollable* scrollable);
	void es_scrollable_set_auto_scroll(EsScrollable* scrollable, bool autoScroll);
	void es_scrollable_reset(EsScrollable* scrollable);
	void es_scrollable_update(EsScrollable* scrollable, int32_t deltaTime, const float size[2], EsScrollableChildren children);
	void es_scrollable_content_size(EsScrollableChildren children, float out[2]);
	void es_scrollable_position(const EsScrollable* scrollable, float out[2]);
	bool es_scrollable_at_end(const EsScrollable* scrollable);
}

#endif   // ES_RUST_SCROLLABLE_H
