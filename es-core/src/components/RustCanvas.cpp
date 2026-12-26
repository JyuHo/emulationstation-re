#include "components/RustCanvas.h"

#include "math/Transform4x4f.h"
#include "renderers/Renderer.h"

namespace
{
	void screen(void*, float* out)
	{
		out[0] = static_cast<float>(Renderer::getScreenWidth());
		out[1] = static_cast<float>(Renderer::getScreenHeight());
	}

	bool shows(void*, const float* transform, const float* size)
	{
		return Renderer::isVisibleOnScreen(Renderer::getScreenRect(rustTransform(transform), Vector2f(size[0], size[1])));
	}

	void setMatrix(void*, const float* matrix)
	{
		Renderer::setMatrix(rustTransform(matrix));
	}

	void rect(void*, const float* area, uint32_t color)
	{
		Renderer::drawRect(area[0], area[1], area[2], area[3], color);
	}

	void roundRect(void*, const float* area, float radius, uint32_t color)
	{
		Renderer::drawRoundRect(area[0], area[1], area[2], area[3], radius, color);
	}

	bool hasShaders(void*)
	{
		return Renderer::supportShaders();
	}

	void borderedRect(void*, const float* area, const uint32_t* colors, float border, float radius)
	{
		Renderer::drawSolidRectangle(area[0], area[1], area[2], area[3], colors[0], colors[1], border, radius);
	}
}   // namespace

EsWidgetCanvas rustCanvas(RustComponent* component)
{
	EsWidgetCanvas canvas = {};
	canvas.context = component;
	canvas.screen = screen;
	canvas.shows = shows;
	canvas.setMatrix = setMatrix;
	canvas.rect = rect;
	canvas.roundRect = roundRect;
	canvas.hasShaders = hasShaders;
	canvas.borderedRect = borderedRect;
	addTextures(canvas);
	return canvas;
}
