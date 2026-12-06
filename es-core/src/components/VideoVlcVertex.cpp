#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"

#include "AudioManager.h"
#include "ImageIO.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>
#include <vlc/libvlc_version.h>
#include <vlc/vlc.h>

#include <cmath>

void VideoVlcComponent::setColorShift(unsigned int color)
{
	mColorShift = color;
}

void VideoVlcComponent::updateVertices()
{
	if (!mTexture)
		return;

	auto textureSize = mTexture->getSize();

	Vector2f topLeft = mSize * mTopLeftCrop;
	Vector2f bottomRight = mSize * mBottomRightCrop;

	Vector2f paddingOffset;

	if (mPadding != Vector4f::Zero())
	{
		paddingOffset = mPadding.xy() - (mPadding.xy() + mPadding.zw()) * mOrigin;
		topLeft += paddingOffset;
		bottomRight += paddingOffset;
	}

	const float px = mTexture->isTiled() ? mSize.x() / textureSize.x() : 1.0f;
	const float py = mTexture->isTiled() ? mSize.y() / textureSize.y() : 1.0f;

	const unsigned int color = Renderer::convertColor(mColorShift);

	mVertices[0] = {
		{ topLeft.x(), topLeft.y() },
		{ mTopLeftCrop.x(), 1.0f - mBottomRightCrop.y() },
		color
	};

	mVertices[1] = {
		{ topLeft.x(), bottomRight.y() },
		{ mTopLeftCrop.x(), py - mTopLeftCrop.y() },
		color
	};

	mVertices[2] = {
		{ bottomRight.x(), topLeft.y() },
		{ mBottomRightCrop.x() * px, 1.0f - mBottomRightCrop.y() },
		color
	};

	mVertices[3] = {
		{ bottomRight.x(), bottomRight.y() },
		{ mBottomRightCrop.x() * px, py - mTopLeftCrop.y() },
		color
	};

	// Fix vertices for min Target
	if (mTargetIsMin)
	{
		auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();
		Vector2f targetSizePos = (mSize - targetSize) * mOrigin + paddingOffset;

		float x = targetSizePos.x();
		float y = targetSizePos.y();
		float r = x + targetSize.x();
		float b = y + targetSize.y();

		mVertices[0].pos[0] = x;
		mVertices[0].pos[1] = y;

		mVertices[1].pos[0] = x;
		mVertices[1].pos[1] = b;

		mVertices[2].pos[0] = r;
		mVertices[2].pos[1] = y;

		mVertices[3].pos[0] = r;
		mVertices[3].pos[1] = b;
	}

	/*
	// round vertices
	for (int i = 0; i < 4; ++i)
	    mVertices[i].pos.round();
	*/
	/*
	if (mFlipX)
	{
	    for (int i = 0; i < 4; ++i)
	        mVertices[i].tex[0] = px - mVertices[i].tex[0];
	}

	if (mFlipY)
	{
	    for (int i = 0; i < 4; ++i)
	        mVertices[i].tex[1] = py - mVertices[i].tex[1];
	}
	*/
	updateColors();
	updateRoundCorners();
}

void VideoVlcComponent::updateColors()
{
	float t = mFadeIn;
	if (mFadeIn < 1.0)
	{
		t = 1.0 - mFadeIn;
		t -= 1;   // cubic ease in
		t = Math::lerp(0, 1, t * t * t + 1);
		t = 1.0 - t;
	}

	float opacity = (getOpacity() / 255.0f) * t;

	if (hasStoryBoard() && currentStoryBoardHasProperty("opacity") && isStoryBoardRunning())
		opacity = (getOpacity() / 255.0f);

	unsigned int color = Renderer::convertColor((mColorShift & 0xFFFFFF00u) | (unsigned char)((mColorShift & 0xFFu) * opacity));

	mVertices[0].col = color;
	mVertices[1].col = color;
	mVertices[2].col = color;
	mVertices[3].col = color;
}

void VideoVlcComponent::setRoundCorners(float value)
{
	if (mRoundCorners == value)
		return;

	VideoComponent::setRoundCorners(value);
	updateRoundCorners();
}

void VideoVlcComponent::updateRoundCorners()
{
	if (mRoundCorners <= 0 || Renderer::shaderSupportsCornerSize(mCustomShader.path))
	{
		mRoundCornerStencil.clear();
		return;
	}

	float x = 0;
	float y = 0;
	float size_x = mSize.x();
	float size_y = mSize.y();

	if (mTargetIsMin)
	{
		Vector2f targetSizePos = (mTargetSize - mSize) * mOrigin * -1;

		x = targetSizePos.x();
		y = targetSizePos.y();
		size_x = mTargetSize.x();
		size_y = mTargetSize.y();
	}

	float radius = mRoundCorners < 1 ? Math::max(size_x, size_y) * mRoundCorners : mRoundCorners;
	mRoundCornerStencil = Renderer::createRoundRect(x, y, size_x, size_y, radius);
}
