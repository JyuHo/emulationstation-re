#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"

#include "AudioManager.h"
#include "ImageIO.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "es_rust.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>
#include <vlc/libvlc_version.h>
#include <vlc/vlc.h>

#include <cmath>

Vector2f VideoVlcComponent::getSize() const
{
	const EsImage image = getImage();
	Vector2f size;
	es_image_shown_size(&image, &size.x());
	return size;
}

void VideoVlcComponent::setResize(float width, float height)
{
	if (mSize.x() != 0 && mSize.y() != 0 && !mTargetIsMax && !mTargetIsMin && mTargetSize.x() == width && mTargetSize.y() == height)
		return;

	mTargetSize = Vector2f(width, height);
	mSize = mTargetSize;
	mTargetIsMax = false;
	mTargetIsMin = false;
	mStaticImage.setMaxSize(width, height);
	resize();
}

void VideoVlcComponent::setMaxSize(float width, float height)
{
	if (mSize.x() != 0 && mSize.y() != 0 && mTargetIsMax && !mTargetIsMin && mTargetSize.x() == width && mTargetSize.y() == height)
		return;

	mTargetSize = Vector2f(width, height);
	mSize = mTargetSize;
	mTargetIsMax = true;
	mTargetIsMin = false;
	mStaticImage.setMaxSize(width, height);
	resize();
}

void VideoVlcComponent::setMinSize(float width, float height)
{
	if (mSize.x() != 0 && mSize.y() != 0 && mTargetIsMin && !mTargetIsMax && mTargetSize.x() == width && mTargetSize.y() == height)
		return;

	mTargetSize = Vector2f(width, height);
	mSize = mTargetSize;
	mTargetIsMax = false;
	mTargetIsMin = true;
	mStaticImage.setMaxSize(width, height);
	resize();
}

void VideoVlcComponent::onVideoStarted()
{
	VideoComponent::onVideoStarted();
	resize();
}

EsImage VideoVlcComponent::getImage() const
{
	return {
		.size = { mSize.x(), mSize.y() },
		.target = { mTargetSize.x(), mTargetSize.y() },
		.padding = { mPadding.x(), mPadding.y(), mPadding.z(), mPadding.w() },
		.origin = { mOrigin.x(), mOrigin.y() },
		.cropStart = { mTopLeftCrop.x(), mTopLeftCrop.y() },
		.cropEnd = { mBottomRightCrop.x(), mBottomRightCrop.y() },
		.isMax = mTargetIsMax,
		.isMin = mTargetIsMin,
		.isTiled = false,
		.isDrawing = false,
		.flipsX = false,
		.flipsY = false,
		.startsAtTop = true,
	};
}

void VideoVlcComponent::resize()
{
	if (!mTexture)
		return;

	const Vector2f textureSize((float)mVideoWidth, (float)mVideoHeight);

	if (textureSize == Vector2f::Zero())
		return;

	EsImage image = getImage();
	es_image_resize(&image, &textureSize.x());
	mSize = Vector2f(image.size[0], image.size[1]);
	mTopLeftCrop = Vector2f(image.cropStart[0], image.cropStart[1]);
	mBottomRightCrop = Vector2f(image.cropEnd[0], image.cropEnd[1]);

	mTexture->rasterizeAt(Math::rasterSize(mSize.x()), Math::rasterSize(mSize.y()));
	onSizeChanged();
}

void VideoVlcComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();   // NOLINT(bugprone-parent-virtual-call): intentionally skip VideoComponent
	updateVertices();
}

void VideoVlcComponent::onPaddingChanged()
{
	GuiComponent::onPaddingChanged();
	resize();
	updateVertices();
}
