#pragma once
#ifndef ES_RUST_RENDER_DEMO_H
#define ES_RUST_RENDER_DEMO_H

// Part of es_rust.h: the rendering demo screen (es-utils/src/render_demo.rs).

#include "es_rust_text.h"

extern "C"
{
	enum class EsRenderDemoFont : uint8_t
	{
		Title,
		Big,
		Body,
		Small,
		BigThreeQuarter,
		BigSixtyFive,
	};
	// Positions and sizes are parts of the screen
	struct EsRenderDemoText
	{
		uint8_t page;
		EsText text;
		float x;
		float y;
		float width;
		float height;
		EsRenderDemoFont font;
		uint32_t color;
		uint32_t glowColor;
		uint32_t glowSize;
		bool hasGlowOffset;
		float glowOffsetX;
		float glowOffsetY;
		float letterSpacing;
		bool autoScrollVertical;
		bool isStats;
	};
	void es_render_demo_texts(void* context, void (*add)(void* context, const EsRenderDemoText* def));

	enum class EsRenderDemoPropertyKind : uint8_t
	{
		Int,
		Float,
		Text,
	};
	struct EsRenderDemoProperty
	{
		EsRenderDemoPropertyKind kind;
		EsText name;
		uint32_t integer;
		float number;
		EsText text;
	};
	struct EsRenderDemoRect
	{
		uint8_t page;
		float x;
		float y;
		float width;
		float height;
		const EsRenderDemoProperty* properties;
		size_t propertyCount;
	};
	void es_render_demo_rects(void* context, void (*add)(void* context, const EsRenderDemoRect* def));

	int32_t es_render_demo_font_size(EsRenderDemoFont font, float screenHeight);

	struct EsRenderDemo;
	EsRenderDemo* es_render_demo_new(bool hasCaptureDir);
	void es_render_demo_free(EsRenderDemo* demo);
	struct EsRenderDemoUpdate
	{
		bool statsChanged;
		bool pageChanged;
		bool quit;
	};
	EsRenderDemoUpdate es_render_demo_update(EsRenderDemo* demo, int32_t deltaMs);
	uint8_t es_render_demo_page(const EsRenderDemo* demo);
	uint8_t es_render_demo_set_page(EsRenderDemo* demo, int32_t page);
	bool es_render_demo_capture_pending(const EsRenderDemo* demo);
	void es_render_demo_captured(EsRenderDemo* demo);

	struct EsRenderDemoStats
	{
		uint64_t quads;
		uint64_t draws;
		uint64_t singleQuadDraws;
		uint64_t indexedDraws;
		uint64_t pboUploads;
		bool renderOnDemand;
		bool videoPreviews;
		bool menuBackdropBlur;
		bool ecoMode;
	};
	void es_render_demo_stats_text(const EsRenderDemoStats* stats, EsText driver, EsText screenshots, void* out, EsAppend append);
	void es_render_demo_capture_name(int32_t page, void* out, EsAppend append);
}

#endif   // ES_RUST_RENDER_DEMO_H
