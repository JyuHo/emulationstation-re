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

	// Renderer::GpuVertex: what is sent to the graphics card
	struct EsCorner
	{
		float place[4];
		uint32_t color;
	};
	struct EsCorners
	{
		const EsCorner* items;
		size_t count;
	};
	void es_corners_pack(EsVertices vertices, EsCorner* out);
	void es_corners_size(EsVertices vertices, float (*size)[2]);   // what is drawn, for the shaders

	// The rectangles, that are sent together as long as they are drawn the same way
	enum class EsQuadTexture : uint8_t
	{
		None,
		Missing,
		Alpha,   // the letters
		Color
	};
	struct EsQuads
	{
		size_t count;
		size_t step;     // from one rectangle to the next, in corners
		size_t offset;   // of the first corner
	};
	EsQuads es_quads_waiting(EsVertices strip, EsQuadTexture texture);                                 // none: it is drawn alone
	void es_quads_put(const float* matrix, EsVertices vertices, EsQuads quads, EsCorner* out);   // 16 numbers for the matrix, 4 corners for each quad
	void es_quads_indices(uint16_t count, uint16_t* out);                                              // 6 for each one
	void es_quads_triangles(EsCorners corners, EsCorner* out);                                         // 6 corners for each one

	// The memory of the graphics card for the corners
	struct EsStream
	{
		size_t capacity;
		size_t used;
	};
	size_t es_stream_reserve(EsStream* stream, size_t count, bool* isNew);   // isNew: with a new memory, of this capacity

	// The shaders of the themes
	void es_shader_code(EsText file, EsText part, EsText version, void* out, EsAppend append);   // version: when the file has none
	void es_shader_preset(EsText file, void* out, EsAppend addShader, void (*addParameter)(void* out, EsText name, EsText value));
	void es_shader_four_numbers(EsText value, float (*numbers)[4]);   // a color, or numbers

	// The part of the screen that they change, and the picture they work on
	struct EsEffectArea
	{
		int32_t x;
		int32_t y;
		int32_t width;
		int32_t height;
		int32_t pictureWidth;
		int32_t pictureHeight;
	};
	bool es_effect_area(const float (*place)[4], float smaller, EsEffectArea* area);   // false: it is out of the screen
	float es_effect_smaller_for_blur(EsText blur);
	void es_effect_corners(const EsEffectArea* area, bool isTurned, float (*corners)[4][4]);   // on the screen, then in the picture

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
