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

		applyThemeToLabel(elem, ES_TILE_DEFAULT);
		applyThemeToLabel(elem, ES_TILE_SELECTED);

		bool hasVisible = elem->has("visible");
		mOptions->isLabelMerged = es_tile_label_merged(elem->has("pos"), elem->has("size"), mOptions->looks[ES_TILE_DEFAULT].label.size[0]);

		// Apply theme to the <text name="gridtile:selected"> element
		elem = theme->getElement(view, "gridtile_selected", "text");
		if (elem == nullptr)
			elem = theme->getElement(view, "gridtile:selected", "text");
		if (elem == nullptr)   // Apply theme to the <text name="gridtile.text:selected"> element
			elem = theme->getElement(view, "gridtile.text:selected", "text");

		if (elem)
		{
			applyThemeToLabel(elem, ES_TILE_SELECTED);
			if (hasVisible && !elem->has("visible"))
				mOptions->looks[ES_TILE_SELECTED].label.isVisible = mOptions->looks[ES_TILE_DEFAULT].label.isVisible;
		}
	}

	// Apply theme to the <ninepatch name="gridtile"> element
	elem = theme->getElement(view, "gridtile", "ninepatch");
	if (elem == nullptr)   // Apply theme to the <ninepatch name="gridtile.background"> element
		elem = theme->getElement(view, "gridtile.background", "ninepatch");

	if (elem != nullptr)
	{
		mBackground.applyTheme(theme, view, element, properties);
		mAssets[ES_TILE_DEFAULT].Background.applyTheme(elem);
		mAssets[ES_TILE_SELECTED].Background.applyTheme(elem);
	}

	// Apply theme to the <ninepatch name="gridtile:selected"> element
	elem = theme->getElement(view, "gridtile:selected", "ninepatch");
	if (elem == nullptr)   // Apply theme to the <ninepatch name="gridtile.background:selected"> element
		elem = theme->getElement(view, "gridtile.background:selected", "ninepatch");

	if (elem)
		mAssets[ES_TILE_SELECTED].Background.applyTheme(elem);

	// Once the video plays
	mOptions->looks[ES_TILE_VIDEO] = mOptions->looks[ES_TILE_SELECTED];
	mAssets[ES_TILE_VIDEO] = mAssets[ES_TILE_SELECTED];

	if (!applyThemeToLabel(theme->getElement(view, "gridtile:videoplaying", "text"), ES_TILE_VIDEO))
		applyThemeToLabel(theme->getElement(view, "gridtile.text:videoplaying", "text"), ES_TILE_VIDEO);

	applyThemeToPicture(theme->getElement(view, "gridtile.image:videoplaying", "image"), ES_TILE_VIDEO, ES_TILE_PICTURE);
	applyThemeToPicture(theme->getElement(view, "gridtile.marquee:videoplaying", "image"), ES_TILE_VIDEO, ES_TILE_MARQUEE);
	applyThemeToPicture(theme->getElement(view, "gridtile.favorite:selected", "image"), ES_TILE_VIDEO, ES_TILE_FAVORITE);
	applyThemeToPicture(theme->getElement(view, "gridtile.cheevos:selected", "image"), ES_TILE_VIDEO, ES_TILE_CHEEVOS);
	applyThemeToPicture(theme->getElement(view, "gridtile.overlay:videoplaying", "image"), ES_TILE_VIDEO, ES_TILE_OVERLAY);
}
