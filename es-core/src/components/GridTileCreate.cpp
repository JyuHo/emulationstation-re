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
	return es_tile_fit(rustTile()) == ES_TILE_COVER;
}

ImageComponent* GridTileComponent::createPicture(EsTilePart part)
{
	static constexpr float Z_INDEXES[ES_TILE_PICTURES] = { 0, 20, 15, 15, 25 };

	auto& picture = mPictures[part];
	if (picture != nullptr)
		return picture;

	picture = new ImageComponent(mWindow);
	picture->setOrigin(0.5f, 0.5f);
	if (part != ES_TILE_PICTURE)
		picture->setDefaultZIndex(Z_INDEXES[part]);
	if (part != ES_TILE_PICTURE && part != ES_TILE_MARQUEE)
		picture->setVisible(false);

	addChild(picture);
	return picture;
}

void GridTileComponent::removePicture(EsTilePart part)
{
	auto& picture = mPictures[part];
	if (picture == nullptr)
		return;

	removeChild(picture);
	delete picture;
	picture = nullptr;
}

void GridTileComponent::createVideo()
{
	if (mVideo != nullptr)
		return;

	auto vlc = new VideoVlcComponent(mWindow);
	vlc->setEffect(ES_FILM_SIZE);

	// video
	mVideo = vlc;
	mVideo->setOrigin(0.5f, 0.5f);
	mVideo->setStartDelay(VIDEODELAY);
	mVideo->setDefaultZIndex(11);
	addChild(mVideo);
}
