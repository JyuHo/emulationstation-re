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

void GridTileComponent::applyThemeVideo(const std::shared_ptr<ThemeData>& theme, const std::string& view)
{
	const ThemeData::ThemeElement* grid = theme->getElement(view, view == "system" ? "imagegrid" : "gamegrid", "imagegrid");
	// Old Non-Templated grid
	if (grid && grid->has("showVideoAtDelay"))
	{
		createVideo();

		if (theme->getElement(view, "gridtile", "video"))
			mVideo->applyTheme(theme, view, "gridtile", ThemeFlags::ALL ^ (ThemeFlags::PATH));
		else if (theme->getElement(view, "gridtile.video", "video"))
			mVideo->applyTheme(theme, view, "gridtile.video", ThemeFlags::ALL ^ (ThemeFlags::PATH));
	}
	else if (mVideo != nullptr)
	{
		removeChild(mVideo);
		delete mVideo;
		mVideo = nullptr;
	}
}

// A picture that only some themes have
void GridTileComponent::applyThemeImage(const std::shared_ptr<ThemeData>& theme, const std::string& view, EsTilePart part, const std::string& name)
{
	const auto elem = theme->getElement(view, name, "image");
	if (elem == nullptr)
	{
		removePicture(part);
		return;
	}

	const bool isMarquee = part == ES_TILE_MARQUEE;
	createPicture(part)->applyTheme(theme, view, name, isMarquee ? ThemeFlags::ALL ^ (ThemeFlags::PATH) : ThemeFlags::ALL);

	if (!isMarquee)
		mOptions->looks[ES_TILE_DEFAULT].pictures[part].fit = ES_TILE_STRETCH;
	applyThemeToPicture(elem, ES_TILE_DEFAULT, part);

	mOptions->looks[ES_TILE_SELECTED].pictures[part] = mOptions->looks[ES_TILE_DEFAULT].pictures[part];
	mAssets[ES_TILE_SELECTED].Shaders[part] = mAssets[ES_TILE_DEFAULT].Shaders[part];
	applyThemeToPicture(theme->getElement(view, name + ":selected", "image"), ES_TILE_SELECTED, part);
}

void GridTileComponent::applyThemeImages(const std::shared_ptr<ThemeData>& theme, const std::string& view)
{
	if (const auto elem = theme->getElement(view, "gridtile.image", "image"))
	{
		mPictures[ES_TILE_PICTURE]->applyTheme(theme, view, "gridtile.image", ThemeFlags::ALL ^ (ThemeFlags::PATH));

		applyThemeToPicture(elem, ES_TILE_DEFAULT, ES_TILE_PICTURE);
		applyThemeToPicture(elem, ES_TILE_SELECTED, ES_TILE_PICTURE);
	}
	applyThemeToPicture(theme->getElement(view, "gridtile.image:selected", "image"), ES_TILE_SELECTED, ES_TILE_PICTURE);

	mHasStandardMarquee = theme->getElement(view, "gridtile.marquee", "image") != nullptr;
	applyThemeImage(theme, view, ES_TILE_MARQUEE, "gridtile.marquee");
	applyThemeImage(theme, view, ES_TILE_FAVORITE, "gridtile.favorite");
	applyThemeImage(theme, view, ES_TILE_CHEEVOS, "gridtile.cheevos");
	applyThemeImage(theme, view, ES_TILE_OVERLAY, "gridtile.overlay");
}
