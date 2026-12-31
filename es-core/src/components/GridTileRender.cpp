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
#include "components/RustCanvas.h"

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
	if (mOptions->hasTemplate || !mVisible)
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

	const auto picture = mPictures[ES_TILE_PICTURE];
	const bool isInside = es_tile_fit(rustTile()) == ES_TILE_INSIDE;

	if (!mImageLoaded && picture != nullptr && picture->getTextureSize() != Vector2i::Zero())
	{
		if (isInside)
		{
			picture->onPaddingChanged();
			resize();
		}
		mImageLoaded = true;
	}

	if (renderBackground && (mImageLoaded || !isInside))
		mBackground.render(parentTrans * getTransform());

	const EsWidgetCanvas canvas = rustCanvas(this);
	Transform4x4f trans;
	if (!es_widget_render(rustTile(), rustNumbers(parentTrans), &canvas, &trans.r0().x()))
		return;

	if (mOptions->hasTemplate)
	{
		for (auto child : mChildren)
			if (child->isVisible() && child->getExtraType() == ExtraType::EXTRACHILDREN)
				child->render(trans);

		return;
	}

	renderPictures(trans);
}

// The picture or the video, what is under it, then all that is over it
void GridTileComponent::renderPictures(const Transform4x4f& trans)
{
	const auto picture = mPictures[ES_TILE_PICTURE];
	const auto overlay = mPictures[ES_TILE_OVERLAY];
	const auto isShown = [](ImageComponent* image)
	{ return image != nullptr && image->hasImage() && image->isVisible(); };

	const float refZindex = picture != nullptr ? picture->getZIndex() : (mVideo != nullptr ? mVideo->getZIndex() : 10.0f);

	const bool isOverlayUnder = isShown(overlay) && picture != nullptr && overlay->getZIndex() < refZindex;
	if (isOverlayUnder)
		overlay->render(trans);

	for (auto child : mChildren)
		if (child->isVisible() && child->getExtraType() == ExtraType::EXTRACHILDREN && child->getZIndex() < refZindex)
			child->render(trans);

	const bool hasVideo = mVideo != nullptr;
	const bool hidesPicture = es_tile_video_hides_picture(mOptions->isDefaultPicture, isMinSizeTile(), isSelected(), hasVideo,
	    hasVideo && mVideo->isPlaying(), hasVideo && mVideo->isFading());
	if (picture != nullptr && !hidesPicture)
		picture->render(trans);

	if (isSelected() && !mVideoPath.empty() && mVideo != nullptr)
		mVideo->render(trans);

	if (es_tile_end_picture(state(), false))
		Renderer::popClipRect();

	std::vector<GuiComponent*> zOrdered;

	for (auto child : mChildren)
		if (child->isVisible() && child->getExtraType() == ExtraType::EXTRACHILDREN && child->getZIndex() >= refZindex)
			zOrdered.push_back(child);

	const auto marquee = mPictures[ES_TILE_MARQUEE];
	if (marquee != nullptr && marquee->hasImage())
		zOrdered.push_back(marquee);
	else
		zOrdered.push_back(&mLabel);

	for (const auto image : { mPictures[ES_TILE_FAVORITE], mPictures[ES_TILE_CHEEVOS], isOverlayUnder ? nullptr : overlay })
		if (isShown(image))
			zOrdered.push_back(image);

	std::stable_sort(zOrdered.begin(), zOrdered.end(), [](GuiComponent* a, GuiComponent* b)
	    { return b->getZIndex() > a->getZIndex(); });

	for (auto comp : zOrdered)
		comp->render(trans);

	if (es_tile_end_picture(state(), true))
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
