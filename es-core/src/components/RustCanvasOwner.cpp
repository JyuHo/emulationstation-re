// What a component that is written in Rust still has in C++: its shader and what it changes behind it
#include "components/RustCanvas.h"

#include "components/RustThemeComponent.h"
#include "renderers/ShaderRust.h"

#include <algorithm>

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
	// Only the components with properties of the themes have shaders. null for the other ones
	RustThemeComponent* themed(void* component)
	{
		return dynamic_cast<RustThemeComponent*>(static_cast<RustComponent*>(component));
	}

	void giveShader(void* component, void* out, void (*use)(void* out, const EsGlShader* shader))
	{
		const RustThemeComponent* owner = themed(component);
		if (owner == nullptr || owner->getShader().path.empty())
		{
			use(out, nullptr);
			return;
		}

		const std::vector<EsGlParameter> parameters = Renderer::toRust(owner->getShader().parameters);
		const EsGlShader shader = { Utils::RustText::view(owner->getShader().path), { parameters.data(), parameters.size() } };
		use(out, &shader);
	}

	void changeBehind(void* component, const float* transform, const float* size)
	{
		if (RustThemeComponent* owner = themed(component))
			owner->changeBehind(rustTransform(transform), Vector2f(size[0], size[1]));
	}
}   // namespace

void addOwner(EsWidgetCanvas& canvas)
{
	canvas.shader = giveShader;
	canvas.changeBehind = changeBehind;
}
