#include "components/RectangleComponent.h"

#include "es_rust_widget.h"
#include "resources/TextureResource.h"

RectangleComponent::RectangleComponent(Window* window)
    : RustThemeComponent(window)
{
	es_rectangle_init(state());
	setShader(":/shaders/border.glsl");
}

bool RectangleComponent::bindTexture(int /*number*/)
{
	if (mWhiteTexture == nullptr)
		mWhiteTexture = TextureResource::get(":/white.png");

	return mWhiteTexture != nullptr && mWhiteTexture->bind();
}

void RectangleComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());
	if (!elem)
		return;

	setFromTheme(*elem);
	GuiComponent::applyTheme(theme, view, element, properties);
}
