#pragma once
#ifndef ES_RUST_GL_H
#define ES_RUST_GL_H

// The part of es_rust.h for the drawing with OpenGL, see renderers/Renderer_GL3.h.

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

	// A context, that has to be the current one of the thread each time. Nothing is done when it is null
	struct EsGl;
	EsGl* es_gl_open(const EsGlFunctions* functions, const void* (*find)(const char* name), bool isEs);   // null: the driver is too old
	void es_gl_close(EsGl* gl);                                                                           // before the context is destroyed
	void es_gl_reset(EsGl* gl);                                                                           // forgets what the themes brought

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
	size_t es_gl_texture_memory(EsGl* gl);                 // of all of them, in bytes

	void es_gl_set_projection(EsGl* gl, const float matrix[16]);
	void es_gl_set_matrix(EsGl* gl, const float matrix[16]);
	void es_gl_set_viewport(EsGl* gl, EsRect place);   // from the top left of the window
	void es_gl_set_scissor(EsGl* gl, EsRect place);    // empty: the whole window
	void es_gl_set_stencil(EsGl* gl, EsVertices shape);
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
