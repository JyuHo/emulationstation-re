// Grid tile state.
//
// These setters update the paths and flags used by the renderer. Images and
// videos are loaded lazily so a large grid does not allocate textures for
// tiles that are currently off screen.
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
#include "utils/RustText.h"

#define VIDEODELAY 100

Vector2f GridTileComponent::getDefaultTileSize()
{
	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	float size[2];
	es_tile_default_size(screen, size);
	return Vector2f(size[0], size[1]);
}

bool GridTileComponent::isSelected() const
{
	return es_tile_is_selected(state());
}

void GridTileComponent::setImage(const std::string& path, bool isDefaultImage)
{
	const auto image = mPictures[ES_TILE_PICTURE];
	if (image == nullptr)
		return;

	mOptions->isDefaultPicture = es_tile_is_default_picture(isDefaultImage, Utils::RustText::view(path));

	if (mCurrentPath == path)
		return;

	mCurrentPath = path;

	image->setImage(path, false, MaxSizeInfo(getLargestSize(), mOptions->looks[ES_TILE_SELECTED].pictures[ES_TILE_PICTURE].fit != ES_TILE_INSIDE), false);

	mImageLoaded = image->getTextureSize() != Vector2i::Zero();
	resize();
}

// The size to load the pictures for
Vector2f GridTileComponent::getLargestSize() const
{
	const float selected[2] = { mOptions->looks[ES_TILE_SELECTED].size[0], mOptions->looks[ES_TILE_SELECTED].size[1] };
	const float size[2] = { mSize.x(), mSize.y() };
	float largest[2];
	es_tile_largest_size(size, selected, largest);
	return Vector2f(largest[0], largest[1]);
}

void GridTileComponent::setMarquee(const std::string& path)
{
	const auto marquee = mPictures[ES_TILE_MARQUEE];
	if (marquee == nullptr || mCurrentMarquee == path)
		return;

	mCurrentMarquee = path;
	marquee->setImage(path, false, MaxSizeInfo(getLargestSize()), false);
	resize();
}

void GridTileComponent::setCheevos(bool cheevos)
{
	if (mPictures[ES_TILE_CHEEVOS] == nullptr)
		return;

	mPictures[ES_TILE_CHEEVOS]->setVisible(cheevos);
	resize();
}

void GridTileComponent::setFavorite(bool favorite)
{
	if (mPictures[ES_TILE_FAVORITE] == nullptr)
		return;

	mPictures[ES_TILE_FAVORITE]->setVisible(favorite);
	resize();
}

void GridTileComponent::resetImages()
{
	updateBindings(nullptr);

	setLabel("");
	setImage("");
	setMarquee("");
	stopVideo();
}

void GridTileComponent::setLabel(const std::string& name)
{
	if (mLabel.getText() == name)
		return;

	mLabel.setText(name);
	resize();
}

void GridTileComponent::setVideo(const std::string& path, float defaultDelay)
{
	if (mVideoPath == path)
		return;

	mVideoPath = path;

	if (mVideo != nullptr)
	{
		if (defaultDelay >= 0.0)
			mVideo->setStartDelay(defaultDelay);

		if (mVideoPath.empty())
			stopVideo();
	}

	resize();
}
