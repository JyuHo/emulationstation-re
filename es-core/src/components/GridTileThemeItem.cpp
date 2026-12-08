// Item-template path: when the grid declares an <itemTemplate>, the tile
// delegates its children to that element and skips the legacy parsing.
#include "GridTileComponent.h"

#include "resources/TextureResource.h"
#include "ThemeData.h"

#include <algorithm>

#include "animations/LambdaAnimation.h"
#include "ImageIO.h"

#include "components/VideoVlcComponent.h"
#include "utils/FileSystemUtil.h"

#include "Settings.h"
#include "ImageGridComponent.h"

#define VIDEODELAY 100

bool GridTileComponent::applyThemeItemTemplate(const std::shared_ptr<ThemeData>& theme, const std::string& view, const ThemeData::ThemeElement* grid)
{
	if (grid)
	{
		auto itemTemplate = std::find_if(grid->children.cbegin(), grid->children.cend(), [](const std::pair<std::string, ThemeData::ThemeElement>& ss)
		    { return ss.first == "itemTemplate"; });
		if (itemTemplate != grid->children.cend())
		{
			mHasItemTemplate = true;
			mScaleOrigin = Vector2f::Zero();

			applyStoryboard(&itemTemplate->second);
			loadThemedChildren(&itemTemplate->second);

			mBackground.setVisible(false);

			if (mImage != nullptr)
			{
				removeChild(mImage);
				delete mImage;
				mImage = nullptr;
			}

			if (mVideo != nullptr)
			{
				removeChild(mVideo);
				delete mVideo;
				mVideo = nullptr;
			}

			removeChild(&mBackground);
			removeChild(&mLabel);

			return true;
		}
	}

	return false;
}
