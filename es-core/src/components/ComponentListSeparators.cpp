#include "components/ComponentListRenderHelpers.h"

#include "renderers/Renderer.h"

void renderComponentListSeparators(const Transform4x4f& trans, const std::vector<float>& rowHeights, const std::vector<bool>& groups,
    float width, float sizeY, float cameraOffset, float opacity, unsigned int separatorColor, unsigned int groupSeparatorColor)
{
	if (separatorColor == 0 && groupSeparatorColor == 0)
		return;

	Renderer::setMatrix(trans);

	bool prevIsGroup = false;
	float y = 0;

	for (unsigned int i = 0; i < rowHeights.size(); i++)
	{
		auto height = rowHeights[i];
		if (height >= 0)
		{
			if (y - cameraOffset + height >= 0)
			{
				if (prevIsGroup && groupSeparatorColor != separatorColor)
					Renderer::drawRect(0.0f, y - 2.0f, width, 1.0f, (groupSeparatorColor & 0xFFFFFF00u) | (unsigned char)((groupSeparatorColor & 0xFFu) * opacity));
				else if (separatorColor != 0)
					Renderer::drawRect(0.0f, y, width, 1.0f, (separatorColor & 0xFFFFFF00u) | (unsigned char)((separatorColor & 0xFFu) * opacity));
			}

			y += height;
			if (y - cameraOffset > sizeY)
				break;
		}

		prevIsGroup = groups[i];
	}

	Renderer::drawRect(0.0f, y, width, 1.0f, (separatorColor & 0xFFFFFF00u) | (unsigned char)((separatorColor & 0xFFu) * opacity));
}
