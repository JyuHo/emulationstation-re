#pragma once
// The C++ code that es-utils/src/image_layout.rs replaced: parts of ImageComponent*.cpp and of VideoVlc*.cpp.

#include "es_rust.h"
#include "math/Misc.h"
#include "math/Vector2f.h"
#include "math/Vector2i.h"
#include "math/Vector4f.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cmath>

namespace OldImage
{
	struct Vertex
	{
		Vector2f pos;
		Vector2f tex;
		unsigned int col = 0;
	};

	struct Texture
	{
		Vector2f physical;
		Vector2i size;
		bool tiled = false;
		bool scalable = false;
		Vector2f getPhysicalSize() const { return physical; }
		Vector2i getSize() const { return size; }
		bool isTiled() const { return tiled; }
		bool isScalable() const { return scalable; }
	};

	struct MaxSizeInfo
	{
		MaxSizeInfo(Vector2f _size, bool _covers) : size(_size), covers(_covers) { }
		MaxSizeInfo() : isEmpty(true) { }
		static const MaxSizeInfo Empty;
		Vector2f size;
		bool covers = false;
		bool isEmpty = false;
	};
	inline const MaxSizeInfo MaxSizeInfo::Empty;

	struct State
	{
		Vector2f mSize, mTargetSize, mOrigin, mTopLeftCrop, mBottomRightCrop;
		Vector4f mPadding;
		bool mFlipX = false, mFlipY = false, mTargetIsMax = false, mTargetIsMin = false;
		unsigned int mColorShift = 0xFFFFFFFF, mColorShiftEnd = 0xFFFFFFFF;
		bool mColorGradientHorizontal = false;
		unsigned char mOpacity = 255, mFadeOpacity = 255;
		bool mFading = false;
		float mFadeIn = 1.0f;
		float mRoundCorners = 0.0f;
		float mRound[5] = {};
		Vertex mVertices[4];
		Texture* mTexture = nullptr;
		int mVideoWidth = 0, mVideoHeight = 0;
	};

	namespace Renderer
	{
		inline Vector2f screen;
		inline float getScreenWidth() { return screen.x(); }
		inline float getScreenHeight() { return screen.y(); }
	}

	// clang-format off
	namespace ImageIO
	{
		// Already in Rust, and compared by the parity test of the pictures
		inline Vector2f adjustPictureSizeF(Vector2f imageSize, Vector2f maxSize, bool externSize)
		{
			const EsArea size = es_picture_fit({ imageSize.x(), imageSize.y() }, { maxSize.x(), maxSize.y(), externSize });
			return Vector2f(size.width, size.height);
		}
	}

	struct Image : State
	{
Vector2i getTextureSize() const { return mTexture->getSize(); }
void cropLeft(float percent)
{
	if (percent < 0.0f)
		percent = 0.0f;
	else if (percent > 1.0f)
		percent = 1.0f;
	mTopLeftCrop.x() = percent;
}

void cropTop(float percent)
{
	if (percent < 0.0f)
		percent = 0.0f;
	else if (percent > 1.0f)
		percent = 1.0f;
	mTopLeftCrop.y() = percent;
}

void cropRight(float percent)
{
	if (percent < 0.0f)
		percent = 0.0f;
	else if (percent > 1.0f)
		percent = 1.0f;
	mBottomRightCrop.x() = 1.0f - percent;
}

void cropBot(float percent)
{
	if (percent < 0.0f)
		percent = 0.0f;
	else if (percent > 1.0f)
		percent = 1.0f;
	mBottomRightCrop.y() = 1.0f - percent;
}

void crop(float left, float top, float right, float bot)
{
	cropLeft(left);
	cropTop(top);
	cropRight(right);
	cropBot(bot);
}

void uncrop()
{
	crop(0, 0, 0, 0);
}

void resize()
{
	if (!mTexture || mTexture->getSize() == Vector2i::Zero())   // !isLoaded())
		return;

	const Vector2f textureSize = mTexture->getPhysicalSize();
	if (textureSize == Vector2f::Zero())
		return;

	auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();

	if (mTexture->isTiled())
	{
		uncrop();
		mSize = targetSize;
	}
	else
	{
		// SVG rasterization is determined by height (see SVGResource.cpp), and rasterization is done in terms of pixels
		// if rounding is off enough in the rasterization step (for images with extreme aspect ratios), it can cause cutoff when the aspect ratio breaks
		// so, we always make sure the resultant height is an integer to make sure cutoff doesn't happen, and scale width from that
		// (you'll see this scattered throughout the function)
		// this is probably not the best way, so if you're familiar with this problem and have a better solution, please make a pull request!

		if (mTargetIsMax)
		{
			uncrop();
			mSize = textureSize;

			Vector2f resizeScale((targetSize.x() / mSize.x()), (targetSize.y() / mSize.y()));

			if (resizeScale.x() < resizeScale.y())
			{
				mSize[0] *= resizeScale.x();   // this will be mTargetSize.x(). We can't exceed it, nor be lower than it.
				// we need to make sure we're not creating an image larger than max size
				// mSize[1] = Math::min(Math::round(mSize[1] *= resizeScale.x()), mTargetSize.y());
				mSize[1] = Math::min(mSize[1] *= resizeScale.x(), targetSize.y());
			}
			else
			{
				// mSize[1] = Math::round(mSize[1] * resizeScale.y()); // this will be mTargetSize.y(). We can't exceed it.
				mSize[1] = mSize[1] * resizeScale.y();   // this will be mTargetSize.y(). We can't exceed it.

				// for SVG rasterization, always calculate width from rounded height (see comment above)
				// we need to make sure we're not creating an image larger than max size
				mSize[0] = Math::min((mSize[1] / textureSize.y()) * textureSize.x(), targetSize.x());
			}
		}
		else if (mTargetIsMin)
		{
			// mSize = ImageIO::getPictureMinSize(textureSize, mTargetSize);
			mSize = textureSize;

			Vector2f resizeScale((targetSize.x() / mSize.x()), (targetSize.y() / mSize.y()));

			if (resizeScale.x() > resizeScale.y())
			{
				mSize[0] *= resizeScale.x();
				mSize[1] *= resizeScale.x();

				float cropPercent = (mSize.y() - targetSize.y()) / (mSize.y() * 2);
				crop(0, cropPercent, 0, cropPercent);
			}
			else
			{
				mSize[0] *= resizeScale.y();
				mSize[1] *= resizeScale.y();

				float cropPercent = (mSize.x() - targetSize.x()) / (mSize.x() * 2);
				crop(cropPercent, 0, cropPercent, 0);
			}

			// for SVG rasterization, always calculate width from rounded height (see comment above)
			// we need to make sure we're not creating an image smaller than min size
			// mSize[1] = Math::max(Math::round(mSize[1]), mTargetSize.y());
			// mSize[0] = Math::max((mSize[1] / textureSize.y()) * textureSize.x(), mTargetSize.x());
		}
		else
		{
			uncrop();
			// if both components are set, we just stretch
			// if no components are set, we don't resize at all
			mSize = targetSize == Vector2f::Zero() ? textureSize : targetSize;

			// if only one component is set, we resize in a way that maintains aspect ratio
			// for SVG rasterization, we always calculate width from rounded height (see comment above)
			if (!targetSize.x() && targetSize.y())
			{
				// mSize[1] = Math::round(mTargetSize.y());
				mSize[1] = targetSize.y();
				mSize[0] = (mSize.y() / textureSize.y()) * textureSize.x();
			}
			else if (targetSize.x() && !targetSize.y())
			{
				// mSize[1] = Math::round((mTargetSize.x() / textureSize.x()) * textureSize.y());
				mSize[1] = (targetSize.x() / textureSize.x()) * textureSize.y();
				mSize[0] = (mSize.y() / textureSize.y()) * textureSize.x();
			}
		}
	}

	// mSize[0] = Math::round(mSize.x());
	// mSize[1] = Math::round(mSize.y());

}

void updateVertices()
{
	if (!mTexture || mTexture->getSize() == Vector2i::Zero())
		return;

	Vector2f topLeft = mSize * mTopLeftCrop;
	Vector2f bottomRight = mSize * mBottomRightCrop;

	Vector2f paddingOffset;

	if (mPadding != Vector4f::Zero())
	{
		paddingOffset = mPadding.xy() - (mPadding.xy() + mPadding.zw()) * mOrigin;
		topLeft += paddingOffset;
		bottomRight += paddingOffset;
	}

	const float px = mTexture->isTiled() ? mSize.x() / getTextureSize().x() : 1.0f;
	const float py = mTexture->isTiled() ? mSize.y() / getTextureSize().y() : 1.0f;
	const unsigned int color = (mColorShift);
	const unsigned int colorEnd = (mColorShiftEnd);

	mVertices[0] = {
		{ topLeft.x(), topLeft.y() },
		{ mTopLeftCrop.x(), py - mTopLeftCrop.y() }, color
	};

	mVertices[1] = {
		{ topLeft.x(), bottomRight.y() },
		{ mTopLeftCrop.x(), 1.0f - mBottomRightCrop.y() }, mColorGradientHorizontal ? colorEnd : color
	};

	mVertices[2] = {
		{ bottomRight.x(), topLeft.y() },
		{ mBottomRightCrop.x() * px, py - mTopLeftCrop.y() }, mColorGradientHorizontal ? color : colorEnd
	};

	mVertices[3] = {
		{ bottomRight.x(), bottomRight.y() },
		{ mBottomRightCrop.x() * px, 1.0f - mBottomRightCrop.y() }, color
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

	if (mTexture && mTexture->isScalable())
	{
		// For SVG images we need to round vertices in order to be precisely aligned
		for (int i = 0; i < 4; ++i)
			mVertices[i].pos.round();
	}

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

}

Vector2f getSize() const
{
	if (mTargetIsMax && mPadding != Vector4f::Zero())
	{
		auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();

		if (mSize.x() == targetSize.x())
			return Vector2f(mSize.x() + mPadding.x() + mPadding.z(), mSize.y());
		else if (mSize.y() == targetSize.y())
			return Vector2f(mSize.x(), mSize.y() + mPadding.y() + mPadding.w());
	}

	return mSize * (mBottomRightCrop - mTopLeftCrop);
}

const MaxSizeInfo getMaxSizeInfo()
{
	if (!mSize.empty())
	{
		float maxScale = 1.0f;

		if (mTargetSize.empty())
		{
			auto size = mSize - mPadding.xy() - mPadding.zw();
			size *= maxScale;

			// Make sure it's not bigger that screen res
			if (size.x() > Renderer::getScreenWidth() || size.y() > Renderer::getScreenHeight())
				size = ImageIO::adjustPictureSizeF(size, Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight()), mTargetIsMin);

			if (size.x() > 32 && size.y() > 32)
				return MaxSizeInfo(size, mTargetIsMin);

			return MaxSizeInfo::Empty;
		}

		auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();
		targetSize *= maxScale;

		// Make sure it's not bigger that screen res
		if (targetSize.x() > Renderer::getScreenWidth() || targetSize.y() > Renderer::getScreenHeight())
			targetSize = ImageIO::adjustPictureSizeF(targetSize, Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight()), mTargetIsMin);

		if (targetSize.x() > 32 && targetSize.y() > 32)
			return MaxSizeInfo(targetSize, mTargetIsMin);
	}

	return MaxSizeInfo::Empty;
}

void updateColors()
{
	float opacity = (mOpacity * (mFading ? mFadeOpacity / 255.0 : 1.0)) / 255.0;

	const unsigned int color = ((mColorShift & 0xFFFFFF00u) | (unsigned char)((mColorShift & 0xFFu) * opacity));
	const unsigned int colorEnd = ((mColorShiftEnd & 0xFFFFFF00u) | (unsigned char)((mColorShiftEnd & 0xFFu) * opacity));

	mVertices[0].col = color;
	mVertices[1].col = mColorGradientHorizontal ? colorEnd : color;
	mVertices[2].col = mColorGradientHorizontal ? color : colorEnd;
	mVertices[3].col = colorEnd;
}

void updateRoundCorners()
{
	if (mRoundCorners <= 0)
	{
		return;
	}

	float x = 0;
	float y = 0;
	float size_x = mSize.x();
	float size_y = mSize.y();

	if (mTargetIsMin)
	{
		auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();

		Vector2f targetSizePos = (targetSize - mSize) * mOrigin * -1;

		x = targetSizePos.x();
		y = targetSizePos.y();
		size_x = targetSize.x();
		size_y = targetSize.y();
	}

	float radius = mRoundCorners < 1 ? Math::max(size_x, size_y) * mRoundCorners : mRoundCorners;
	mRound[0] = x; mRound[1] = y; mRound[2] = size_x; mRound[3] = size_y; mRound[4] = radius;
}
	};

	struct Video : State
	{
void crop(float left, float top, float right, float bot)
{
	mTopLeftCrop.x() = Math::clamp(left, 0.0f, 1.0f);
	mTopLeftCrop.y() = Math::clamp(top, 0.0f, 1.0f);
	mBottomRightCrop.x() = 1.0f - Math::clamp(right, 0.0f, 1.0f);
	mBottomRightCrop.y() = 1.0f - Math::clamp(bot, 0.0f, 1.0f);
}

void resize()
{
	if (!mTexture)
		return;

	const Vector2f textureSize((float)mVideoWidth, (float)mVideoHeight);

	if (textureSize == Vector2f::Zero())
		return;

	auto targetSize = mTargetSize - mPadding.xy() - mPadding.zw();

	if (mTargetIsMax)
	{
		crop(0, 0, 0, 0);
		mSize = textureSize;

		Vector2f resizeScale((targetSize.x() / mSize.x()), (targetSize.y() / mSize.y()));

		if (resizeScale.x() < resizeScale.y())
		{
			mSize[0] *= resizeScale.x();   // this will be mTargetSize.x(). We can't exceed it, nor be lower than it.
			// we need to make sure we're not creating an image larger than max size
			// mSize[1] = Math::min(Math::round(mSize[1] *= resizeScale.x()), mTargetSize.y());
			mSize[1] = Math::min(mSize[1] *= resizeScale.x(), targetSize.y());
		}
		else
		{
			// mSize[1] = Math::round(mSize[1] * resizeScale.y()); // this will be mTargetSize.y(). We can't exceed it.
			mSize[1] = mSize[1] * resizeScale.y();   // this will be mTargetSize.y(). We can't exceed it.

			// for SVG rasterization, always calculate width from rounded height (see comment above)
			// we need to make sure we're not creating an image larger than max size
			mSize[0] = Math::min((mSize[1] / textureSize.y()) * textureSize.x(), targetSize.x());
		}
	}
	else if (mTargetIsMin)
	{
		// mSize = ImageIO::getPictureMinSize(textureSize, mTargetSize);
		mSize = textureSize;

		Vector2f resizeScale((targetSize.x() / mSize.x()), (targetSize.y() / mSize.y()));

		if (resizeScale.x() > resizeScale.y())
		{
			mSize[0] *= resizeScale.x();
			mSize[1] *= resizeScale.x();

			float cropPercent = (mSize.y() - targetSize.y()) / (mSize.y() * 2);
			crop(0, cropPercent, 0, cropPercent);
		}
		else
		{
			mSize[0] *= resizeScale.y();
			mSize[1] *= resizeScale.y();

			float cropPercent = (mSize.x() - targetSize.x()) / (mSize.x() * 2);
			crop(cropPercent, 0, cropPercent, 0);
		}

		// for SVG rasterization, always calculate width from rounded height (see comment above)
		// we need to make sure we're not creating an image smaller than min size
		// mSize[1] = Math::max(Math::round(mSize[1]), mTargetSize.y());
		// mSize[0] = Math::max((mSize[1] / textureSize.y()) * textureSize.x(), mTargetSize.x());
	}
	else
	{
		crop(0, 0, 0, 0);
		// if both components are set, we just stretch
		// if no components are set, we don't resize at all
		mSize = targetSize == Vector2f::Zero() ? textureSize : targetSize;

		// if only one component is set, we resize in a way that maintains aspect ratio
		// for SVG rasterization, we always calculate width from rounded height (see comment above)
		if (!targetSize.x() && targetSize.y())
		{
			// mSize[1] = Math::round(mTargetSize.y());
			mSize[1] = targetSize.y();
			mSize[0] = (mSize.y() / textureSize.y()) * textureSize.x();
		}
		else if (targetSize.x() && !targetSize.y())
		{
			// mSize[1] = Math::round((mTargetSize.x() / textureSize.x()) * textureSize.y());
			mSize[1] = (targetSize.x() / textureSize.x()) * textureSize.y();
			mSize[0] = (mSize.y() / textureSize.y()) * textureSize.x();
		}
	}

}

void updateVertices()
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

	const unsigned int color = (mColorShift);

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

}

void updateColors()
{
	float t = mFadeIn;
	if (mFadeIn < 1.0)
	{
		t = 1.0 - mFadeIn;
		t -= 1;   // cubic ease in
		t = Math::lerp(0, 1, t * t * t + 1);
		t = 1.0 - t;
	}

	float opacity = (mOpacity / 255.0f) * t;


	unsigned int color = ((mColorShift & 0xFFFFFF00u) | (unsigned char)((mColorShift & 0xFFu) * opacity));

	mVertices[0].col = color;
	mVertices[1].col = color;
	mVertices[2].col = color;
	mVertices[3].col = color;
}

void updateRoundCorners()
{
	if (mRoundCorners <= 0)
	{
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
	mRound[0] = x; mRound[1] = y; mRound[2] = size_x; mRound[3] = size_y; mRound[4] = radius;
}
	};
	// clang-format on
}   // namespace OldImage
