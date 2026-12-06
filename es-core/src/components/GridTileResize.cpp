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

void GridTileComponent::resize()
{
	if (mHasItemTemplate)
		return;

	auto& currentProperties = getCurrentProperties();

	Vector2f& size = currentProperties.Size;
	if (mSize != size)
		setSize(size);

	bool isDefaultImage = mIsDefaultImage;   // && (mCurrentPath == ":/folder.svg" || mCurrentPath == ":/cartridge.svg");

	float height = (int)(size.y() * currentProperties.Label.size.y());
	float labelHeight = height;

	if (!currentProperties.Label.Visible || mLabelMerged || currentProperties.Label.size.x() == 0)
		height = 0;

	float topPadding = currentProperties.Padding.y();
	float bottomPadding = std::max(currentProperties.Padding.w(), height);

	Vector2f imageOffset = Vector2f(currentProperties.Padding.x(), currentProperties.Padding.y());
	Vector2f imageSize(size.x() - currentProperties.Padding.x() - currentProperties.Padding.z(), size.y() - topPadding - bottomPadding);

	// Image
	if (currentProperties.Image.Loaded)
	{
		if (isDefaultImage)
		{
			imageOffset.x() += imageSize.x() * 0.05;
			imageSize.x() *= 0.90;
		}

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
			mVideo->setPosition(size.x() / 2.0f, (size.y() - height) / 2.0f);

			if (currentProperties.Image.sizeMode == "size")
				mVideo->setSize(imageSize.x(), size.y() - topPadding - bottomPadding);
			else
				mVideo->setMaxSize(imageSize.x(), size.y() - topPadding - bottomPadding);
		}
	}

	// Background when SelectionMode == "image"
	Vector3f bkPosition = Vector3f::Zero();
	Vector2f bkSize = size;

	if (mImage != nullptr && currentProperties.SelectionMode == "image" && mImage->getSize() != Vector2f(0, 0))
	{
		if (currentProperties.Image.sizeMode == "minSize")
		{
			if (!mLabelMerged && currentProperties.Label.Visible)
				bkSize = Vector2f(size.x(), size.y() - bottomPadding + topPadding);
		}
		else
		{
			bkPosition = Vector3f(imageOffset.x() - mSelectedProperties.Padding.x(), imageOffset.y() - mSelectedProperties.Padding.y(), 0);
			bkSize = Vector2f(imageSize.x() + 2 * mSelectedProperties.Padding.x(), imageSize.y() + 2 * mSelectedProperties.Padding.y());
		}
	}

	// Background when animating
	if (mSelectedZoomPercent != 1.0f && mAnimPosition.x() != 0 && mAnimPosition.y() != 0 && mSelected)
	{
		float x = mPosition.x() + bkPosition.x();
		float y = mPosition.y() + bkPosition.y();

		x = mAnimPosition.x() * (1.0 - mSelectedZoomPercent) + x * mSelectedZoomPercent;
		y = mAnimPosition.y() * (1.0 - mSelectedZoomPercent) + y * mSelectedZoomPercent;

		bkPosition = Vector3f(x - mPosition.x(), y - mPosition.y(), 0);
	}

	mBackground.setPosition(bkPosition);
	mBackground.setSize(bkSize);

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
