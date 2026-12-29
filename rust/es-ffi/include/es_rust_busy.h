#pragma once
#ifndef ES_RUST_BUSY_H
#define ES_RUST_BUSY_H

// Part of es_rust.h: the busy box and its animation (es-utils/src/busy_widget.rs, animated_image.rs).

#include "es_rust_widget.h"

extern "C"
{
	struct EsFont;

	// A picture that shows its frames one after the other
	struct EsAnimationFrame
	{
		EsText path;
		int32_t time;   // in milliseconds
	};
	struct EsAnimationFrames
	{
		const EsAnimationFrame* items;
		size_t count;
	};
	void es_animated_image_init(EsComponent* component, const EsTextures* textures);
	void es_animated_image_load(EsComponent* component, EsAnimationFrames frames, bool isLoop);
	void es_animated_image_reset(EsComponent* component);

	// The box that says that something is being done
	struct EsBusyLook
	{
		EsText backgroundPath;
		uint32_t edgeColor;
		uint32_t centerColor;
		float corner[2];
		uint32_t textColor;
	};
	void es_busy_init(EsComponent* component, const EsTextures* textures, const EsFont* font, EsText text, const EsBusyLook* look);
	void es_busy_set_text(EsComponent* component, EsText text);
	void es_busy_set_fixed_width(EsComponent* component, float width);
	void es_busy_fit(EsComponent* component);
	void es_busy_set_background(EsComponent* component, bool isVisible);
}

#endif   // ES_RUST_BUSY_H
