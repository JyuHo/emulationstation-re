#pragma once
#ifndef ES_RUST_RENDER_H
#define ES_RUST_RENDER_H

// The part of es_rust.h for the renderer, see renderers/Renderer.h.

#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>

extern "C"
{
	struct EsNumbers
	{
		const float* items;
		size_t count;
	};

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
}

#endif   // ES_RUST_RENDER_H
