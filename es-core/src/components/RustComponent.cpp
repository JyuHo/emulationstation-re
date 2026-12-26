#include "components/RustComponent.h"

#include "es_rust_widget.h"
#include "renderers/Renderer.h"

#include <algorithm>

namespace
{
	Transform4x4f toTransform(const float* numbers)
	{
		Transform4x4f transform;
		std::copy_n(numbers, 16, &transform.r0().x());
		return transform;
	}

	void screen(void*, float* out)
	{
		out[0] = static_cast<float>(Renderer::getScreenWidth());
		out[1] = static_cast<float>(Renderer::getScreenHeight());
	}

	bool shows(void*, const float* transform, const float* size)
	{
		return Renderer::isVisibleOnScreen(Renderer::getScreenRect(toTransform(transform), Vector2f(size[0], size[1])));
	}

	void setMatrix(void*, const float* matrix)
	{
		Renderer::setMatrix(toTransform(matrix));
	}

	void rect(void*, const float* area, uint32_t color)
	{
		Renderer::drawRect(area[0], area[1], area[2], area[3], color);
	}

	void roundRect(void*, const float* area, float radius, uint32_t color)
	{
		Renderer::drawRoundRect(area[0], area[1], area[2], area[3], radius, color);
	}

	const EsCanvas CANVAS = { nullptr, screen, shows, setMatrix, rect, roundRect };
}   // namespace

void RustComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);
	es_widget_update(state(), deltaTime);
}

void RustComponent::render(const Transform4x4f& parentTrans)
{
	Transform4x4f parent = parentTrans;
	es_widget_render(state(), &parent.r0().x(), &CANVAS);
}
