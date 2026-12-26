#include "GridTileComponent.h"

#include "resources/TextureResource.h"
#include "ThemeData.h"
#include "es_rust_tile.h"

#include <algorithm>

#include "animations/LambdaAnimation.h"
#include "ImageIO.h"

#include "components/VideoVlcComponent.h"
#include "utils/FileSystemUtil.h"

#include "Settings.h"
#include "ImageGridComponent.h"

#define VIDEODELAY 100

void GridTileComponent::resize()
{
	if (mHasItemTemplate)
		return;

	auto& currentProperties = getCurrentProperties();

	Vector2f& size = currentProperties.Size;
	if (mSize != size)
		setSize(size);

	bool isDefaultImage = mIsDefaultImage;   // && (mCurrentPath == ":/folder.svg" || mCurrentPath == ":/cartridge.svg");

	const auto& label = currentProperties.Label;
	const auto& padding = currentProperties.Padding;
	const EsTile tile = {
		{ size.x(), size.y() }, { padding.x(), padding.y(), padding.z(), padding.w() },
		label.size.y(), label.Visible && !mLabelMerged && label.size.x() != 0, isDefaultImage && currentProperties.Image.Loaded
	};
	EsTilePlaces places = es_tile_places(&tile);
	const float labelHeight = places.labelHeight;
	Vector2f imageOffset(places.place[0], places.place[1]);
	Vector2f imageSize(places.size[0], places.size[1]);

	// Image
	if (currentProperties.Image.Loaded)
	{
		currentProperties.Image.updateImageComponent(mImage, imageOffset, imageSize, false);

		if (mImage != nullptr && isDefaultImage)
			mImage->setRoundCorners(0);

		if (mImage != nullptr && currentProperties.Image.sizeMode != "maxSize" && isDefaultImage)
			mImage->setMaxSize(imageSize.x(), imageSize.y());
	}
	else if (mImage != nullptr)
	{
		// Retrocompatibility : imagegrid.image is not defined
		mImage->setOrigin(0.5f, 0.5f);
		mImage->setPosition(imageOffset.x() + imageSize.x() / 2.0f, imageOffset.y() + imageSize.y() / 2.0f);
		mImage->setColorShift(currentProperties.Image.color);
		mImage->setMirroring(currentProperties.Image.reflexion);

		if (currentProperties.Image.sizeMode == "minSize" && !isDefaultImage)
			mImage->setMinSize(imageSize.x(), imageSize.y());
		else if (currentProperties.Image.sizeMode == "size")
			mImage->setSize(imageSize.x(), imageSize.x());
		else
			mImage->setMaxSize(imageSize.x(), imageSize.y());

		//		imageOffset = Vector2f::Zero();
	}

	// Recompute final image size if necessary
	if (mImage != nullptr && currentProperties.Image.sizeMode == "maxSize")
	{
		// If the overlay zindex < image zindex, then keep dimensions
		if (mImageOverlay != nullptr && mImageOverlay->hasImage() && mImageOverlay->isVisible() && mImageOverlay->getZIndex() < mImage->getZIndex())
			;
		else
		{
			auto origin = mImage->getOrigin();
			auto pos = mImage->getPosition();
			imageSize = mImage->getSize();
			imageOffset = Vector2f(pos.x() - imageSize.x() * origin.x(), pos.y() - imageSize.y() * origin.y());
		}
	}

	// Text
	mLabel.setVisible(!mLabel.getText().empty() && (currentProperties.Label.Visible || mIsDefaultImage));

	if (currentProperties.Label.Visible)
	{
		auto szRef = mLabelMerged ? mSize - imageOffset : mSize;

		currentProperties.Label.updateTextComponent(&mLabel, szRef);

		// Automatic layout for not merged labels
		if (currentProperties.Label.pos.x() < 0)
		{
			if (currentProperties.Padding.x() == 0 && !mLabelMerged)
			{
				mLabel.setPosition(mImage->getPosition().x() - mImage->getSize().x() / 2, mImage->getSize().y());
				mLabel.setSize(mImage->getSize().x(), labelHeight);
			}
			else
			{
				mLabel.setPosition(0, szRef.y() - labelHeight);
				mLabel.setSize(size.x(), labelHeight);
			}
		}
	}
	else if (mIsDefaultImage)
	{
		mLabel.setColor(0xFFFFFFFF);
		mLabel.setGlowColor(0x00000010);
		mLabel.setGlowSize(2);
		mLabel.setOpacity(255);
		mLabel.setPosition(mSize.x() * 0.1, mSize.y() * 0.2);
		mLabel.setSize(mSize.x() - mSize.x() * 0.2, mSize.y() - mSize.y() * 0.3);
	}

	// Other controls ( Favorite / Marquee / Overlay )
	if (currentProperties.Favorite.Loaded)
		currentProperties.Favorite.updateImageComponent(mFavorite, imageOffset, imageSize, false);

	if (currentProperties.Cheevos.Loaded)
		currentProperties.Cheevos.updateImageComponent(mCheevos, imageOffset, imageSize, false);

	if (currentProperties.Marquee.Loaded)
		currentProperties.Marquee.updateImageComponent(mMarquee, imageOffset, imageSize, true);

	if (currentProperties.ImageOverlay.Loaded)
		currentProperties.ImageOverlay.updateImageComponent(mImageOverlay, imageOffset, imageSize, false);

	// Video
	if (mVideo != nullptr && mVideo->isPlaying())
	{
		if (currentProperties.Image.sizeMode != "size")
		{
			mVideo->setOrigin(0.5, 0.5);
			mVideo->setPosition(imageOffset.x() + imageSize.x() / 2.0f, imageOffset.y() + imageSize.y() / 2.0f);
			mVideo->setMinSize(imageSize.x(), imageSize.y());

			if (mImage != nullptr)
				mVideo->setRoundCorners(mImage->getRoundCorners());
		}
		else
		{
			mVideo->setOrigin(0.5f, 0.5f);
			mVideo->setPosition(size.x() / 2.0f, (size.y() - places.labelRoom) / 2.0f);

			if (currentProperties.Image.sizeMode == "size")
				mVideo->setSize(imageSize.x(), size.y() - padding.y() - places.bottom);
			else
				mVideo->setMaxSize(imageSize.x(), size.y() - padding.y() - places.bottom);
		}
	}

	// Background when SelectionMode == "image"
	EsTileAround around = EsTileAround::Tile;
	if (mImage != nullptr && currentProperties.SelectionMode == "image" && mImage->getSize() != Vector2f(0, 0))
	{
		if (currentProperties.Image.sizeMode != "minSize")
			around = EsTileAround::Picture;
		else if (!mLabelMerged && label.Visible)
			around = EsTileAround::TileWithoutLabel;
	}

	// The picture can have found its own size
	places.place[0] = imageOffset.x();
	places.place[1] = imageOffset.y();
	places.size[0] = imageSize.x();
	places.size[1] = imageSize.y();
	float background[4];
	es_tile_background(&size[0], &places, padding.y(), &mSelectedProperties.Padding[0], around, background);

	// Background when animating
	if (mSelectedZoomPercent != 1.0f && mAnimPosition.x() != 0 && mAnimPosition.y() != 0 && mSelected)
		es_tile_slide(&mAnimPosition[0], &mPosition[0], mSelectedZoomPercent, background);

	mBackground.setPosition(background[0], background[1]);
	mBackground.setSize(background[2], background[3]);

	currentProperties.Background.updateNinePatchComponent(&mBackground);
	/*
	mBackground.setCornerSize(currentProperties.Background.cornerSize);
	mBackground.setCenterColor(currentProperties.Background.centerColor);
	mBackground.setEdgeColor(currentProperties.Background.edgeColor);
	mBackground.setImagePath(currentProperties.Background.path);
	*/
	if (mSelected && mAnimPosition == Vector3f(0, 0, 0) && mSelectedZoomPercent != 1.0)
		mBackground.setOpacity(mSelectedZoomPercent * 255);
	else
		mBackground.setOpacity(255);
}
