#include "components/ComponentListRenderHelpers.h"

#include "ThemeData.h"
#include "renderers/Renderer.h"

void renderComponentListRowBackground(const Transform4x4f& trans, float selectorOffset, float width, float y, float rowHeight,
    float opacity, bool selected, bool hot)
{
	const auto& menuTheme = ThemeData::getMenuTheme();
	const unsigned int selectorColor = menuTheme->Text.selectorColor;
	const unsigned int selectorGradientColor = menuTheme->Text.selectorGradientColor;
	const unsigned int bgColor = menuTheme->Background.color;
	const bool selectorGradientHorz = menuTheme->Text.selectorGradientType;

	if (selected)
	{
		Renderer::setMatrix(trans);

		if (selectorColor != bgColor && (selectorColor & 0xFFu) != 0)
		{
			Renderer::setMatrix(trans);
			Renderer::drawRect(0.0f, selectorOffset, width, rowHeight,
			    (selectorColor & 0xFFFFFF00u) | (unsigned char)((selectorColor & 0xFFu) * opacity),
			    (selectorGradientColor & 0xFFFFFF00u) | (unsigned char)((selectorGradientColor & 0xFFu) * opacity),
			    selectorGradientHorz);
		}
	}

	if (hot)
	{
		Renderer::setMatrix(trans);

		constexpr float hotOpacity = 0.1f;
		Renderer::drawRect(0.0f, y, width, rowHeight,
		    (selectorColor & 0xFFFFFF00u) | (unsigned char)((selectorColor & 0xFFu) * opacity * hotOpacity),
		    (selectorGradientColor & 0xFFFFFF00u) | (unsigned char)((selectorGradientColor & 0xFFu) * opacity * hotOpacity),
		    selectorGradientHorz);
	}
}
