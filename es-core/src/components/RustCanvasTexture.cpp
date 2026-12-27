// The part of the canvas that needs the component: its texture, its shader and what it changes behind it
#include "components/RustCanvas.h"

#include "components/RustThemeComponent.h"
#include "renderers/Renderer.h"

#include <algorithm>
#include <vector>

Transform4x4f rustTransform(const float* numbers)
{
	Transform4x4f transform;
	std::copy_n(numbers, 16, &transform.r0().x());
	return transform;
}

const float* rustNumbers(const Transform4x4f& transform)
{
	return &transform.r0().x();
}

namespace
{
	// Only the components with properties of the themes have a texture. null for the other ones
	RustThemeComponent* themed(void* component)
	{
		return dynamic_cast<RustThemeComponent*>(static_cast<RustComponent*>(component));
	}

	bool bindTexture(void* component)
	{
		RustThemeComponent* owner = themed(component);
		return owner != nullptr && owner->bindTexture();
	}

	void strip(void* component, const EsWidgetVertex* vertices, size_t count, bool withShader)
	{
		std::vector<Renderer::Vertex> strip;
		strip.reserve(count);
		for (size_t i = 0; i < count; ++i)
		{
			const EsWidgetVertex& vertex = vertices[i];
			strip.emplace_back(Vector2f(vertex.place[0], vertex.place[1]), Vector2f(vertex.texture[0], vertex.texture[1]), Renderer::convertColor(vertex.color));
		}

		RustThemeComponent* owner = themed(component);
		if (withShader && owner != nullptr)
			strip.front().customShader = owner->getShader();

		Renderer::drawTriangleStrips(strip.data(), static_cast<unsigned int>(count));
	}

	void changeBehind(void* component, const float* transform)
	{
		if (RustThemeComponent* owner = themed(component))
			owner->changeBehind(rustTransform(transform));
	}
}   // namespace

void addTextures(EsWidgetCanvas& canvas)
{
	canvas.bindTexture = bindTexture;
	canvas.strip = strip;
	canvas.changeBehind = changeBehind;
}
