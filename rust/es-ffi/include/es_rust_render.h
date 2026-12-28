#pragma once
#ifndef ES_RUST_RENDER_H
#define ES_RUST_RENDER_H

// The part of es_rust.h for the renderer, see renderers/Renderer.h.

#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>

extern "C"
{
	// The frames that are not drawn, because the screen already shows them
	struct EsFrameProbe
	{
		uint64_t current;   // the fingerprint of the frame that is gone through
		uint64_t shown;     // the one of the last frame
		int32_t shownFrame;
		bool isProbing;
		bool isNew;
	};
	bool es_probe_begin(EsFrameProbe* probe, bool hasChanged, int32_t frame);   // whether it is useful to go through the frame
	bool es_probe_end(EsFrameProbe* probe, bool hasChanged);                    // whether the frame has to be drawn
	void es_probe_step(EsFrameProbe* probe, uint32_t step, uint64_t first, uint64_t second);

	struct EsNumbers
	{
		const float* items;
		size_t count;
	};
	void es_probe_numbers(EsFrameProbe* probe, EsNumbers numbers);

	// Renderer::Vertex
	struct EsVertex
	{
		float place[4];   // on the screen, then in the texture
		uint32_t color;
		float saturation;
		float cornerRadius;
		const void* shader;
	};
	struct EsVertices
	{
		const EsVertex* items;
		size_t count;
	};
	void es_probe_vertices(EsFrameProbe* probe, EsVertices vertices);

	// A picture that holds letters
	struct EsAtlas
	{
		int32_t width;
		int32_t height;
		int32_t x;   // where the next letter goes
		int32_t y;
		int32_t rowHeight;
	};
	int32_t es_atlas_side(int32_t fontSize, int32_t width, int32_t height);                       // of a new one, for a letter of this size
	bool es_atlas_place(EsAtlas* atlas, int32_t width, int32_t height, int32_t* x, int32_t* y);   // false: it is full

	struct EsGlyph
	{
		float place[4];   // in its atlas, that is 1 wide and 1 high: where it starts, then its size
		float size[2];
		float bearing[2];   // from where it is written to its left and to its top
		float advance;
	};
	void es_glyph_corners(const EsGlyph* glyph, float left, float top, uint32_t color, bool isRounded, EsVertex (*out)[6]);
	void es_glyphs_gradient(EsVertices letters, uint32_t top, uint32_t bottom, EsVertex* out);   // as many corners

	// Puts a text on the screen
	struct EsTextStyle
	{
		float place[2];
		float width;   // of the lines, 0 if they are not aligned
		float top;     // the height of the letters above the line
		float columnGap;
		uint32_t color;
		uint8_t alignment;   // Alignment of Font.h
	};
	struct EsRect;
	struct EsCanvas
	{
		void* canvas;
		// follows: the last letter is just before it, and kerning is what brings them closer
		bool (*glyph)(void* canvas, uint32_t letter, bool follows, EsGlyph* glyph, float* kerning);
		bool (*picture)(void* canvas, uint32_t letter, float (*size)[2]);   // false: it is a letter
		float (*lineWidth)(void* canvas, EsText line);
		void (*addLetter)(void* canvas, const EsVertex (*corners)[6]);   // the last glyph
		void (*addPicture)(void* canvas, EsRect area);                   // the last picture
	};
	void es_text_draw(EsText text, const EsTextStyle* style, const EsFont* font, const EsCanvas* canvas);
	void es_text_from_right(EsText text, void* out, EsAppend append);   // the letters read from the right, in the order they are drawn
}

#endif   // ES_RUST_RENDER_H
