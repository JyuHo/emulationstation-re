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

void GridTileComponent::applyThemeTextAndBackground(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	const ThemeData::ThemeElement* elem = nullptr;
	// Apply theme to the <text name="gridtile"> element
	elem = theme->getElement(view, "gridtile", "text");
	if (elem == nullptr)   // Apply theme to the <text name="gridtile.text"> element
		elem = theme->getElement(view, "gridtile.text", "text");

	if (elem != nullptr)
	{
		mLabel.applyTheme(theme, view, element, properties);

		mDefaultProperties.Label.applyTheme(elem);
		mSelectedProperties.Label.applyTheme(elem);

		bool hasVisible = elem->has("visible");
		mLabelMerged = elem->has("pos");
		if (!mLabelMerged && elem->has("size"))
			mLabelMerged = mDefaultProperties.Label.size.x() == 0;

		// Apply theme to the <text name="gridtile:selected"> element
		elem = theme->getElement(view, "gridtile_selected", "text");
		if (elem == nullptr)
			elem = theme->getElement(view, "gridtile:selected", "text");
		if (elem == nullptr)   // Apply theme to the <text name="gridtile.text:selected"> element
			elem = theme->getElement(view, "gridtile.text:selected", "text");

		if (elem)
		{
			mSelectedProperties.Label.applyTheme(elem);
			if (hasVisible && !elem->has("visible"))
				mSelectedProperties.Label.Visible = mDefaultProperties.Label.Visible;
		}
	}

	// Apply theme to the <ninepatch name="gridtile"> element
	elem = theme->getElement(view, "gridtile", "ninepatch");
	if (elem == nullptr)   // Apply theme to the <ninepatch name="gridtile.background"> element
		elem = theme->getElement(view, "gridtile.background", "ninepatch");

	if (elem != nullptr)
	{
		mBackground.applyTheme(theme, view, element, properties);
		mDefaultProperties.Background.applyTheme(elem);
		mSelectedProperties.Background.applyTheme(elem);
	}

	// Apply theme to the <ninepatch name="gridtile:selected"> element
	elem = theme->getElement(view, "gridtile:selected", "ninepatch");
	if (elem == nullptr)   // Apply theme to the <ninepatch name="gridtile.background:selected"> element
		elem = theme->getElement(view, "gridtile.background:selected", "ninepatch");

	if (elem)
		mSelectedProperties.Background.applyTheme(elem);

	mVideoPlayingProperties = mSelectedProperties;

	if (!mVideoPlayingProperties.Label.applyTheme(theme->getElement(view, "gridtile:videoplaying", "text")))
		if (!mVideoPlayingProperties.Label.applyTheme(theme->getElement(view, "gridtile.text:videoplaying", "text")))
			mVideoPlayingProperties.Label = mSelectedProperties.Label;

	mVideoPlayingProperties.Image.applyTheme(theme->getElement(view, "gridtile.image:videoplaying", "image"));
	mVideoPlayingProperties.Marquee.applyTheme(theme->getElement(view, "gridtile.marquee:videoplaying", "image"));
	mVideoPlayingProperties.Favorite.applyTheme(theme->getElement(view, "gridtile.favorite:selected", "image"));
	mVideoPlayingProperties.Cheevos.applyTheme(theme->getElement(view, "gridtile.cheevos:selected", "image"));
	mVideoPlayingProperties.ImageOverlay.applyTheme(theme->getElement(view, "gridtile.overlay:videoplaying", "image"));
}
