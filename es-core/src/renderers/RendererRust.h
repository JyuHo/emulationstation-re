#pragma once
#ifndef ES_CORE_RENDERER_RUST_H
#define ES_CORE_RENDERER_RUST_H

// The rectangles and the screen of the renderer, as es-utils/src/geometry.rs knows them.

#include "es_rust.h"
#include "renderers/Renderer.h"

namespace Renderer
{
	// The window, and the size, the place, the margins and the turns of the screen in it
	EsScreen screenGeometry();

	inline EsRect toRust(const Rect& rect)
	{
		return { rect.x, rect.y, rect.w, rect.h };
	}

	inline Rect fromRust(const EsRect& rect)
	{
		return Rect(rect.x, rect.y, rect.width, rect.height);
	}
}   // namespace Renderer

#endif   // ES_CORE_RENDERER_RUST_H
