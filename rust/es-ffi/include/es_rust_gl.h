#pragma once
#ifndef ES_RUST_GL_H
#define ES_RUST_GL_H

// The part of es_rust.h for the drawing with OpenGL, see renderers/Renderer.cpp.

#include "es_rust.h"
#include "es_rust_render.h"

extern "C"
{
	enum class EsGlLevel : uint8_t
	{
		Error,
		Warning,
		Info
	};
	struct EsGlScreen
	{
		int32_t windowHeight;
		int32_t width;
		int32_t height;
		int32_t turns;   // quarters of a turn
		int32_t frame;   // its number
	};
	// What the drawing asks. These functions do not draw
	struct EsGlFunctions
	{
		void (*log)(EsGlLevel level, EsText line);
		void (*screen)(EsGlScreen* screen);
		bool (*resource)(EsText path, void* out, EsAppend append);   // whether there is such a resource
		void (*resourcePath)(EsText path, void* out, EsAppend append);
		void (*resolve)(EsText path, EsText folder, void* out, EsAppend append);
	};

	// What is drawn, always from the same thread, and the context of the window. Nothing is drawn without it
	struct EsGl;
	EsGl* es_gl_new();
	bool es_gl_open(EsGl* gl, const EsGlFunctions* functions, const void* (*find)(const char* name), bool isEs);   // false: the driver is too old
	void es_gl_close(EsGl* gl);                                                                                    // before the context is destroyed
	void es_gl_reset(EsGl* gl);                                                                                    // forgets what the themes brought

	// A frame that the screen already shows is not drawn: it is first gone through without the graphics card
	bool es_gl_probe_begin(EsGl* gl, bool hasChanged, int32_t frame);   // whether it is useful. frame: the number of the last one
	bool es_gl_probe_end(EsGl* gl, bool hasChanged);                    // whether the frame has to be drawn
	bool es_gl_is_probing(EsGl* gl);
	void es_gl_probe_shown(EsGl* gl, int32_t frame);   // of the main loop

	enum class EsGlTextureKind : int32_t
	{
		Color,
		Alpha   // the letters
	};
	struct EsGlTexture
	{
		EsGlTextureKind kind;
		bool isSmooth;
		bool isRepeated;
		bool hasLevels;   // smaller ones, for when it is drawn smaller
		uint32_t size[2];
	};
	uint32_t es_gl_texture_create(EsGl* gl, EsGlTexture texture, const void* pixels);   // 0: it cannot be made. pixels can be null
	void es_gl_texture_destroy(EsGl* gl, uint32_t texture);
	void es_gl_texture_update(EsGl* gl, uint32_t texture, EsGlTextureKind kind, const uint32_t place[4], const void* pixels);
	void es_gl_texture_bind(EsGl* gl, uint32_t texture);   // 0: only colors

	void es_gl_fit(EsGl* gl, const EsScreen* screen);           // the screen has another size, or another place in the window
	void es_gl_fit_margins(EsGl* gl, const EsScreen* screen);   // only its margins changed
	void es_gl_set_matrix(EsGl* gl, const float matrix[16]);
	void es_gl_push_clip(EsGl* gl, EsRect part, const EsScreen* screen);         // the part of the screen that is drawn, in the one before
	bool es_gl_pop_clip(EsGl* gl, const EsScreen* screen);                       // false: there was none
	bool es_gl_shows(EsGl* gl, const float place[4], const EsScreen* screen);   // whether a part of it can be drawn
	void es_gl_cut_round(EsGl* gl, const float place[4], float radius);         // what is drawn next is in this shape
	void es_gl_disable_stencil(EsGl* gl);

	// As Renderer::Blend::Factor
	struct EsGlBlend
	{
		uint32_t source;
		uint32_t destination;
	};
	struct EsGlParameter
	{
		EsText name;
		EsText value;
	};
	struct EsGlParameters
	{
		const EsGlParameter* items;
		size_t count;
	};
	// The one of a theme
	struct EsGlShader
	{
		EsText path;
		EsGlParameters parameters;
	};
	void es_gl_draw_lines(EsGl* gl, EsVertices vertices, EsGlBlend blend);
	void es_gl_draw_strip(EsGl* gl, EsVertices vertices, EsGlBlend blend, bool hasChanged, const EsGlShader* shader);   // hasChanged: since the last strip
	void es_gl_draw_fan(EsGl* gl, EsVertices vertices, EsGlBlend blend);
	void es_gl_draw_rectangle(EsGl* gl, const float place[4], const uint32_t colors[2], float border, float radius);   // colors: inside, border
	void es_gl_draw_plain(EsGl* gl, const float place[4], const uint32_t colors[2], bool fromTop, EsGlBlend blend);   // colors: the first, the last
	void es_gl_draw_round(EsGl* gl, const float place[4], float radius, uint32_t color, EsGlBlend blend);
	uint32_t es_gl_apply_effect(EsGl* gl, EsText path, const float place[4], EsGlParameters parameters, bool isKept);   // isKept: gives a texture, or 0
	bool es_gl_shader_knows_corners(EsGl* gl, EsText path);

	void es_gl_end_frame(EsGl* gl);
	void es_gl_start_frame(EsGl* gl, bool isTransparent);

	struct EsGlCounters
	{
		uint64_t quads;
		uint64_t draws;
		uint64_t singleQuads;
		uint64_t indexedBatches;
		uint64_t pixelBuffers;
		uint64_t batches;
		uint64_t newMemories;
		uint64_t directPixels;
	};
	void es_gl_counters(EsGl* gl, EsGlCounters* counters);
	void es_gl_reset_counters(EsGl* gl);
	void es_gl_picture(EsGl* gl, int32_t width, int32_t height, void* out, EsAppend append);   // from the top, 4 bytes for each pixel
	void es_gl_information(EsGl* gl, void* out, void (*add)(void* out, EsText name, EsText value));
}

#endif   // ES_RUST_GL_H
