// Grid tile rendering.
//
// renderContent() draws the background, image, marquee, video and badges in
// the order expected by the grid view, while update() advances the video and
// selection animations. The selected zoom is applied through the transform.
// Badges are drawn last so they stay readable above the marquee and video,
// and the background is skipped when the theme makes it fully transparent.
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

void GridTileComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (hasStoryBoard() && !isStoryBoardRunning())
		deselectStoryboard(false);

	for (auto comp : enumerateExtraChildrens())
		if (comp->hasStoryBoard() && !comp->isStoryBoardRunning())
			comp->deselectStoryboard(false);

	if (mVideo != nullptr && mVideo->isPlaying() && (mVideo->isFading() || !ALLOWANIMATIONS))
		resize();
}

void GridTileComponent::renderBackground(const Transform4x4f& parentTrans)
{
	if (mHasItemTemplate)
		return;

	if (!mVisible)
		return;

	Transform4x4f trans = parentTrans * getTransform();
	mBackground.render(trans);

	if (Settings::DebugMouse() && mIsMouseOver)
	{
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF000033, 0xFF000033);
	}
}

void GridTileComponent::renderContent(const Transform4x4f& parentTrans, bool renderBackground)
{
	if (!mVisible)
		return;

	bool isMaxSizing = getCurrentProperties().Image.sizeMode == "maxSize";

	if (!mImageLoaded && mImage != nullptr && mImage->getTextureSize() != Vector2i::Zero())
	{
		if (isMaxSizing)
		{
			mImage->onPaddingChanged();
			resize();
		}
		mImageLoaded = true;
	}

	Transform4x4f trans = parentTrans * getTransform();

	if (renderBackground && ((isMaxSizing && mImageLoaded) || !isMaxSizing))
		mBackground.render(trans);

	auto rect = Renderer::getScreenRect(trans, mSize);

	if (mRotation == 0 && trans.r0().y() == 0 && !Renderer::isVisibleOnScreen(rect))
		return;

	if (mHasItemTemplate)
	{
		for (auto child : mChildren)
			if (child->isVisible() && child->getExtraType() == ExtraType::EXTRACHILDREN)
				child->render(trans);

		return;
	}

	auto& currentProperties = getCurrentProperties(false);

	bool isMinSize = !mIsDefaultImage && currentProperties.Image.sizeMode == "minSize";
	if (isMinSize)
	{
		float padding = currentProperties.Padding.x();
		float topPadding = currentProperties.Padding.y();
		float bottomPadding = topPadding;

		if (currentProperties.Label.Visible && !mLabelMerged)
			bottomPadding = std::max((int)topPadding, (int)(mSize.y() * currentProperties.Label.size.y()));

		Transform4x4f tx = trans;
		tx.translate(padding, topPadding);

		int x = (int)Math::round(tx.translation()[0]);
		int y = (int)Math::round(tx.translation()[1]);
		int w = (int)Math::round((mSize.x() - 2 * padding) * tx.r0().x());
		int h = (int)Math::round((mSize.y() - topPadding - bottomPadding) * tx.r1().y());

		Renderer::pushClipRect(x, y, w, h);
	}

	float refZindex = mImage != nullptr ? mImage->getZIndex() : mVideo != nullptr ? mVideo->getZIndex()
	                                                                              : 10.0f;

	bool overlayDrawn = false;
	if (mImageOverlay != nullptr && mImageOverlay->hasImage() && mImageOverlay->isVisible() && mImage != nullptr && mImageOverlay->getZIndex() < refZindex)
	{
		mImageOverlay->render(trans);
		overlayDrawn = true;
	}

	for (auto child : mChildren)
		if (child->isVisible() && child->getExtraType() == ExtraType::EXTRACHILDREN && child->getZIndex() < refZindex)
			child->render(trans);

	if (mImage != nullptr)
	{
		if (!isMinSize || !mSelected || mVideo == nullptr || !(mVideo->isPlaying() && !mVideo->isFading()))
			mImage->render(trans);
	}

	if (mSelected && !mVideoPath.empty() && mVideo != nullptr)
		mVideo->render(trans);

	if (!mLabelMerged && isMinSize)
		Renderer::popClipRect();

	std::vector<GuiComponent*> zOrdered;

	for (auto child : mChildren)
		if (child->isVisible() && child->getExtraType() == ExtraType::EXTRACHILDREN && child->getZIndex() >= refZindex)
			zOrdered.push_back(child);

	if (mMarquee != nullptr && mMarquee->hasImage())
		zOrdered.push_back(mMarquee);
	else
		zOrdered.push_back(&mLabel);

	if (mFavorite != nullptr && mFavorite->hasImage() && mFavorite->isVisible())
		zOrdered.push_back(mFavorite);

	if (mCheevos != nullptr && mCheevos->hasImage() && mCheevos->isVisible())
		zOrdered.push_back(mCheevos);

	if (mImageOverlay != nullptr && mImageOverlay->hasImage() && mImageOverlay->isVisible() && !overlayDrawn)
		zOrdered.push_back(mImageOverlay);

	if (zOrdered.size() > 1)
		std::stable_sort(zOrdered.begin(), zOrdered.end(), [](GuiComponent* a, GuiComponent* b)
		    { return b->getZIndex() > a->getZIndex(); });

	for (auto comp : zOrdered)
		comp->render(trans);

	if (mLabelMerged && isMinSize)
		Renderer::popClipRect();
}

void GridTileComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	if (Settings::DebugMouse() && mIsMouseOver)
	{
		Transform4x4f trans = parentTrans * getTransform();
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF000033, 0xFF000033);
	}

	renderContent(parentTrans, true);
}
