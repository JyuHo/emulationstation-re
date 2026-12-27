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

	bool hasShaders(void*)
	{
		return Renderer::supportShaders();
	}
}   // namespace

EsWidgetCanvas rustCanvas(RustComponent* component)
{
	EsWidgetCanvas canvas = {};
	canvas.context = component;
	canvas.screen = screen;
	canvas.shows = shows;
	canvas.setMatrix = setMatrix;
	canvas.hasShaders = hasShaders;
	addAreas(canvas);
	addShapes(canvas);
	addTextures(canvas);
	return canvas;
}
