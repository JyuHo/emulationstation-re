#pragma once
#ifndef ES_CORE_RENDERER_VERTEX_RUST_H
#define ES_CORE_RENDERER_VERTEX_RUST_H

// The vertices of the renderer, as es-utils/src/quads.rs knows them.

#include "es_rust_render.h"
#include "renderers/Renderer.h"

#include <cstddef>

namespace Renderer
{
	inline EsVertices toRust(const Vertex* vertices, const size_t count)
	{
		static_assert(sizeof(Vertex) == sizeof(EsVertex) && offsetof(Vertex, tex) == 8 && offsetof(Vertex, col) == offsetof(EsVertex, color));
		static_assert(offsetof(Vertex, cornerRadius) == offsetof(EsVertex, cornerRadius) && offsetof(Vertex, customShader) == offsetof(EsVertex, shader));
		return { reinterpret_cast<const EsVertex*>(vertices), vertices == nullptr ? 0 : count };
	}

	inline const Vertex* fromRust(const EsVertex* vertices)
	{
		return reinterpret_cast<const Vertex*>(vertices);
	}
}   // namespace Renderer

#endif   // ES_CORE_RENDERER_VERTEX_RUST_H
