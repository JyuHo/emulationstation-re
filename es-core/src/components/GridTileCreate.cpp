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

bool GridTileComponent::hasMarquee()
{
	return mHasStandardMarquee;
}

bool GridTileComponent::isMinSizeTile()
{
	auto& currentProperties = getCurrentProperties(false);
	return (currentProperties.Image.sizeMode == "minSize");
}

void GridTileComponent::createMarquee()
{
	if (mMarquee != nullptr)
		return;

	mMarquee = new ImageComponent(mWindow);
	mMarquee->setOrigin(0.5f, 0.5f);
	mMarquee->setDefaultZIndex(20);
	addChild(mMarquee);
}

void GridTileComponent::createFavorite()
{
	if (mFavorite != nullptr)
		return;

	mFavorite = new ImageComponent(mWindow);
	mFavorite->setOrigin(0.5f, 0.5f);
	mFavorite->setDefaultZIndex(15);
	mFavorite->setVisible(false);

	addChild(mFavorite);
}

void GridTileComponent::createCheevos()
{
	if (mCheevos != nullptr)
		return;

	mCheevos = new ImageComponent(mWindow);
	mCheevos->setOrigin(0.5f, 0.5f);
	mCheevos->setDefaultZIndex(15);
	mCheevos->setVisible(false);

	addChild(mCheevos);
}

void GridTileComponent::createImageOverlay()
{
	if (mImageOverlay != nullptr)
		return;

	mImageOverlay = new ImageComponent(mWindow);
	mImageOverlay->setOrigin(0.5f, 0.5f);
	mImageOverlay->setDefaultZIndex(25);
	mImageOverlay->setVisible(false);

	addChild(mImageOverlay);
}

void GridTileComponent::createVideo()
{
	if (mVideo != nullptr)
		return;

	auto vlc = new VideoVlcComponent(mWindow);
	vlc->setEffect(VideoVlcFlags::SIZE);

	// video
	mVideo = vlc;
	mVideo->setOrigin(0.5f, 0.5f);
	mVideo->setStartDelay(VIDEODELAY);
	mVideo->setDefaultZIndex(11);
	addChild(mVideo);
}
