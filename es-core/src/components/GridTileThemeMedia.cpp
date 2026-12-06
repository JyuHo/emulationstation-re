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

void GridTileComponent::applyThemeImages(const std::shared_ptr<ThemeData>& theme, const std::string& view)
{
	const ThemeData::ThemeElement* elem = nullptr;
	elem = theme->getElement(view, "gridtile.image", "image");
	if (elem)
	{
		mImage->applyTheme(theme, view, "gridtile.image", ThemeFlags::ALL ^ (ThemeFlags::PATH));

		mDefaultProperties.Image.applyTheme(elem);
		mSelectedProperties.Image.applyTheme(elem);
	}

	elem = theme->getElement(view, "gridtile.image:selected", "image");
	if (elem)
		mSelectedProperties.Image.applyTheme(elem);

	elem = theme->getElement(view, "gridtile.marquee", "image");
	if (elem)
	{
		mHasStandardMarquee = true;
		createMarquee();
		mMarquee->applyTheme(theme, view, "gridtile.marquee", ThemeFlags::ALL ^ (ThemeFlags::PATH));

		mDefaultProperties.Marquee.applyTheme(elem);
		mSelectedProperties.Marquee = mDefaultProperties.Marquee;

		elem = theme->getElement(view, "gridtile.marquee:selected", "image");
		if (elem)
			mSelectedProperties.Marquee.applyTheme(elem);
	}
	else if (mMarquee != nullptr)
	{
		mHasStandardMarquee = false;
		removeChild(mMarquee);
		delete mMarquee;
		mMarquee = nullptr;
	}

	elem = theme->getElement(view, "gridtile.favorite", "image");
	if (elem)
	{
		createFavorite();
		mFavorite->applyTheme(theme, view, "gridtile.favorite", ThemeFlags::ALL);

		mDefaultProperties.Favorite.sizeMode = "size";
		mDefaultProperties.Favorite.applyTheme(elem);
		mSelectedProperties.Favorite = mDefaultProperties.Favorite;

		elem = theme->getElement(view, "gridtile.favorite:selected", "image");
		if (elem)
			mSelectedProperties.Favorite.applyTheme(elem);
	}
	else if (mFavorite != nullptr)
	{
		removeChild(mFavorite);
		delete mFavorite;
		mFavorite = nullptr;
	}

	elem = theme->getElement(view, "gridtile.cheevos", "image");
	if (elem)
	{
		createCheevos();
		mCheevos->applyTheme(theme, view, "gridtile.cheevos", ThemeFlags::ALL);

		mDefaultProperties.Cheevos.sizeMode = "size";
		mDefaultProperties.Cheevos.applyTheme(elem);
		mSelectedProperties.Cheevos = mDefaultProperties.Cheevos;

		elem = theme->getElement(view, "gridtile.cheevos:selected", "image");
		if (elem)
			mSelectedProperties.Cheevos.applyTheme(elem);
	}
	else if (mCheevos != nullptr)
	{
		removeChild(mCheevos);
		delete mCheevos;
		mCheevos = nullptr;
	}

	elem = theme->getElement(view, "gridtile.overlay", "image");
	if (elem)
	{
		createImageOverlay();
		mImageOverlay->applyTheme(theme, view, "gridtile.overlay", ThemeFlags::ALL);

		mDefaultProperties.ImageOverlay.sizeMode = "size";
		mDefaultProperties.ImageOverlay.applyTheme(elem);
		mSelectedProperties.ImageOverlay = mDefaultProperties.ImageOverlay;

		elem = theme->getElement(view, "gridtile.overlay:selected", "image");
		if (elem)
			mSelectedProperties.ImageOverlay.applyTheme(elem);
	}
	else if (mImageOverlay != nullptr)
	{
		removeChild(mImageOverlay);
		delete mImageOverlay;
		mImageOverlay = nullptr;
	}
}
