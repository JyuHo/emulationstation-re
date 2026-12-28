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
}

#endif   // ES_RUST_RENDER_H
