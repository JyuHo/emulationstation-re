// The part of the canvas that draws rectangles and lines
#include "components/RustCanvas.h"

#include "renderers/Renderer.h"

#include <vector>

namespace
{
	void rect(void*, const float* area, uint32_t color)
	{
		Renderer::drawRect(area[0], area[1], area[2], area[3], color);
	}

	void roundRect(void*, const float* area, float radius, uint32_t color)
	{
		Renderer::drawRoundRect(area[0], area[1], area[2], area[3], radius, color);
	}

	void borderedRect(void*, const float* area, const uint32_t* colors, float border, float radius)
	{
		Renderer::drawSolidRectangle(area[0], area[1], area[2], area[3], colors[0], colors[1], border, radius);
	}

	void lines(void*, const float (*lines)[4], size_t count, uint32_t color)
	{
		std::vector<Renderer::Vertex> ends;
		ends.reserve(count * 2);
		for (size_t i = 0; i < count; ++i)
			for (const int end : { 0, 2 })
				ends.emplace_back(Vector2f(lines[i][end], lines[i][end + 1]), Vector2f(0.0f, 0.0f), Renderer::convertColor(color));

		Renderer::bindTexture(0);
		Renderer::drawLines(ends.data(), static_cast<unsigned int>(ends.size()));
	}
}   // namespace

void addShapes(EsWidgetCanvas& canvas)
{
	canvas.rect = rect;
	canvas.roundRect = roundRect;
	canvas.borderedRect = borderedRect;
	canvas.lines = lines;
}
