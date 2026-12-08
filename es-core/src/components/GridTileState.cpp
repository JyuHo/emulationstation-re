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

#define VIDEODELAY 100

Vector2f GridTileComponent::getDefaultTileSize()
{
	Vector2f screen = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	return screen * 0.22f;
}

Vector2f GridTileComponent::getSelectedTileSize() const
{
	return mDefaultProperties.Size * 1.2f;
}

bool GridTileComponent::isSelected() const
{
	return mSelected;
}

void GridTileComponent::setImage(const std::string& path, bool isDefaultImage)
{
	if (mImage == nullptr)
		return;

	if (path == ":/folder.svg" || path == ":/cartridge.svg")
		mIsDefaultImage = true;
	else
		mIsDefaultImage = isDefaultImage;

	if (mCurrentPath == path)
		return;

	mCurrentPath = path;

	if (mSelectedProperties.Size.x() > mSize.x())
		mImage->setImage(path, false, MaxSizeInfo(mSelectedProperties.Size, mSelectedProperties.Image.sizeMode != "maxSize"), false);
	else
		mImage->setImage(path, false, MaxSizeInfo(mSize, mSelectedProperties.Image.sizeMode != "maxSize"), false);

	mImageLoaded = mImage->getTextureSize() != Vector2i::Zero();
	resize();
}

void GridTileComponent::setMarquee(const std::string& path)
{
	if (mMarquee == nullptr)
		return;

	if (mCurrentMarquee == path)
		return;

	mCurrentMarquee = path;

	if (mSelectedProperties.Size.x() > mSize.x())
		mMarquee->setImage(path, false, MaxSizeInfo(mSelectedProperties.Size), false);
	else
		mMarquee->setImage(path, false, MaxSizeInfo(mSize), false);

	resize();
}

void GridTileComponent::setCheevos(bool cheevos)
{
	if (mCheevos == nullptr)
		return;

	mCheevos->setVisible(cheevos);
	resize();
}

void GridTileComponent::setFavorite(bool favorite)
{
	if (mFavorite == nullptr)
		return;

	mFavorite->setVisible(favorite);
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
