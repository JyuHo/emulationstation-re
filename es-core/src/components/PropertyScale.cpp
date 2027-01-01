#include "components/PropertyHelpers.h"

#include "GuiComponent.h"
#include "es_rust_core_grid_image.h"

Vector2f propertyScaleOf(const GuiComponent* component)
{
	const GuiComponent* parent = component->getParent();
	const Vector2f parentSize = parent != nullptr ? parent->getSize() : Vector2f::Zero();
	const Vector2f screen = parent == nullptr ? Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight()) : Vector2f::Zero();
	const float parentIn[2] = { parentSize.x(), parentSize.y() };
	const float screenIn[2] = { screen.x(), screen.y() };
	float scale[2];
	es_core_property_scale(parent != nullptr, parentIn, screenIn, scale);
	return Vector2f(scale[0], scale[1]);
}

Vector2f relativePropertySize(const Vector2f& size, const Vector2f& scale)
{
	const float sizeIn[2] = { size.x(), size.y() };
	const float scaleIn[2] = { scale.x(), scale.y() };
	float relative[2];
	es_core_property_relative_size(sizeIn, scaleIn, relative);
	return Vector2f(relative[0], relative[1]);
}
