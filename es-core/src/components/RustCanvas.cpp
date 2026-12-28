#include "components/RustCanvas.h"

#include "components/RustComponent.h"
#include "renderers/RendererInternal.h"
#include "Settings.h"

namespace
{
	// To find the mistakes of a theme
	void outline(void*, const float* transform, const float* area, bool)
	{
		if (!Settings::DebugImage())
			return;

		Renderer::setMatrix(rustTransform(transform));
		Renderer::drawRect(area[0], area[1], area[2], area[3], 0xFFFF0033);
	}
}   // namespace

EsWidgetCanvas rustCanvas(RustComponent* component)
{
	EsWidgetCanvas canvas = {};
	canvas.context = component;
	canvas.gl = Renderer::Internal::drawing();
	canvas.place = &Renderer::Internal::screen;
	addOwner(canvas);
	canvas.outline = outline;
	return canvas;
}
