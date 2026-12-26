// The part of the canvas for the lists: the gradients, and the parts of the screen that they are kept in
#include "components/RustCanvas.h"

#include "es_rust.h"
#include "renderers/Renderer.h"

namespace
{
	void gradient(void*, const float* area, const uint32_t* colors, bool isHorizontal, EsBlend blend)
	{
		using namespace Renderer;
		static constexpr Blend::Factor FACTORS[][2] = {
			{ Blend::SRC_ALPHA, Blend::ONE_MINUS_SRC_ALPHA },
			{ Blend::ZERO, Blend::ONE_MINUS_SRC_COLOR },
			{ Blend::ONE, Blend::ONE },
		};
		const auto& factors = FACTORS[blend];
		drawRect(area[0], area[1], area[2], area[3], colors[0], colors[1], isHorizontal, factors[0], factors[1]);
	}

	void pushArea(void*, EsRect area)
	{
		Renderer::pushClipRect(area.x, area.y, area.width, area.height);
	}

	void popArea(void*)
	{
		Renderer::popClipRect();
	}
}   // namespace

void addAreas(EsWidgetCanvas& canvas)
{
	canvas.gradient = gradient;
	canvas.pushArea = pushArea;
	canvas.popArea = popArea;
}
