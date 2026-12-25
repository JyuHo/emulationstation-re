#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_WIDGETS_H
#define ES_RUST_TESTS_REFERENCE_OLD_WIDGETS_H

// The layout of NinePatchComponent, RatingComponent and ScrollbarComponent before Rust. Only for the tests.

#include "math/Misc.h"
#include "math/Vector2f.h"
#include "math/Vector4f.h"

#include <cmath>
#include <string>

namespace OldWidgets
{
	struct Vertex
	{
		Vector2f pos;
		Vector2f tex;
	};

	inline void buildFrame(const Vector2f& mSize, const Vector2f& mCornerSize, const Vector4f& mPadding, const Vector2f& texSize, Vertex* mVertices)
	{
		const float imgSizeX[3] = { mCornerSize.x(), mSize.x() - mCornerSize.x() * 2 - mPadding.x() - mPadding.z(), mCornerSize.x() };
		const float imgSizeY[3] = { mCornerSize.y(), mSize.y() - mCornerSize.y() * 2 - mPadding.y() - mPadding.w(), mCornerSize.y() };
		const float imgPosX[3] = { mPadding.x(), mPadding.y() + imgSizeX[0], mPadding.x() + imgSizeX[0] + imgSizeX[1] };
		const float imgPosY[3] = { mPadding.x(), mPadding.y() + imgSizeY[0], mPadding.y() + imgSizeY[0] + imgSizeY[1] };

		const float texSizeX[3] = { mCornerSize.x() / texSize.x(), (texSize.x() - mCornerSize.x() * 2) / texSize.x(), mCornerSize.x() / texSize.x() };
		const float texSizeY[3] = { -mCornerSize.y() / texSize.y(), -(texSize.y() - mCornerSize.y() * 2) / texSize.y(), -mCornerSize.y() / texSize.y() };
		const float texPosX[3] = { 0, texSizeX[0], texSizeX[0] + texSizeX[1] };
		const float texPosY[3] = { 1, 1 + texSizeY[0], 1 + texSizeY[0] + texSizeY[1] };

		int v = 0;
		for (int slice = 0; slice < 9; slice++)
		{
			const int sliceX = slice % 3;
			const int sliceY = slice / 3;
			const Vector2f imgPos = Vector2f(imgPosX[sliceX], imgPosY[sliceY]);
			const Vector2f imgSize = Vector2f(imgSizeX[sliceX], imgSizeY[sliceY]);
			const Vector2f texPos = Vector2f(texPosX[sliceX], texPosY[sliceY]);
			const Vector2f texSize = Vector2f(texSizeX[sliceX], texSizeY[sliceY]);

			mVertices[v + 0] = { { imgPos.x(), imgPos.y() }, { texPos.x(), texPos.y() } };
			mVertices[v + 1] = { { imgPos.x(), imgPos.y() + imgSize.y() }, { texPos.x(), texPos.y() + texSize.y() } };
			mVertices[v + 2] = { { imgPos.x() + imgSize.x(), imgPos.y() }, { texPos.x() + texSize.x(), texPos.y() } };
			mVertices[v + 3] = { { imgPos.x() + imgSize.x(), imgPos.y() + imgSize.y() }, { texPos.x() + texSize.x(), texPos.y() + texSize.y() } };
			v += 4;
		}
	}

	inline float pulse(float mTimer, float mAnimateTiming)
	{
		return std::abs(mAnimateTiming - mTimer) / mAnimateTiming;
	}

	inline unsigned int fade(unsigned int c, unsigned char alpha)
	{
		float opacity = alpha / 255.0;
		return (c & 0xFFFFFF00) | (unsigned char)((c & 0xFF) * opacity);
	}

	const int NUM_RATING_STARS = 5;

	inline void sizeRating(Vector2f& mSize, const Vector4f& mPadding)
	{
		if (mSize.y() == 0)
			mSize[1] = ((mSize.x() - mPadding.x() - mPadding.z()) / NUM_RATING_STARS) + mPadding.y() + mPadding.w();
		else if (mSize.x() == 0)
			mSize[0] = ((mSize.y() - mPadding.y() - mPadding.w()) * NUM_RATING_STARS) + mPadding.x() + mPadding.z();
	}

	inline void buildRating(const Vector2f& mSize, const Vector4f& mPadding, float mValue, bool right, Vertex* mVertices)
	{
		const float numStars = NUM_RATING_STARS;
		const float sz = mSize.x() - mPadding.x() - mPadding.z();
		const float h = mSize.y() - mPadding.y() - mPadding.w();

		float w = h * mValue * numStars;
		float fw = h * numStars;
		float x = 0;
		float y = 0;

		if (mPadding != Vector4f::Zero())
		{
			x = mPadding.x();
			y = mPadding.y();
			w += mPadding.x();
			fw += mPadding.x();
		}

		if (right)
		{
			mVertices[0] = { { sz - fw, y }, { 0.0f, 1.0f } };
			mVertices[1] = { { sz - fw, h }, { 0.0f, 0.0f } };
			mVertices[2] = { { sz - fw + w, y }, { mValue * numStars, 1.0f } };
			mVertices[3] = { { sz - fw + w, h }, { mValue * numStars, 0.0f } };

			mVertices[4] = { { sz - fw, 0.0f }, { 0.0f, 1.0f } };
			mVertices[5] = { { sz - fw, h }, { 0.0f, 0.0f } };
			mVertices[6] = { { sz, 0.0f }, { numStars, 1.0f } };
			mVertices[7] = { { sz, h }, { numStars, 0.0f } };
		}
		else
		{
			mVertices[0] = { { x, y }, { 0.0f, 1.0f } };
			mVertices[1] = { { x, h }, { 0.0f, 0.0f } };
			mVertices[2] = { { w, y }, { mValue * numStars, 1.0f } };
			mVertices[3] = { { w, h }, { mValue * numStars, 0.0f } };

			mVertices[4] = { { x, y }, { 0.0f, 1.0f } };
			mVertices[5] = { { x, h }, { 0.0f, 0.0f } };
			mVertices[6] = { { fw, y }, { numStars, 1.0f } };
			mVertices[7] = { { fw, h }, { numStars, 0.0f } };
		}

		for (int i = 0; i < 8; ++i)
			mVertices[i].pos.round();
	}

	inline float nextRating(float mValue)
	{
		mValue += 1.f / NUM_RATING_STARS;
		if (mValue > 1.0f)
			mValue = 0.0f;
		return mValue;
	}

	inline int side(const std::string& str)
	{
		int mAlignment = 0;
		if (str.find("left") != std::string::npos || str.find("top") != std::string::npos || str.find("reversed") != std::string::npos)
			mAlignment = 1;
		if (str.find("outer") != std::string::npos)
			mAlignment = mAlignment | 2;
		return mAlignment;
	}

	inline Vector4f placeBar(int mAlignment, const Vector2f& position, const Vector2f& size, int screenWidth, int screenHeight, float mScrollSize, bool mVertical)
	{
		if (mVertical)
		{
			int width = screenWidth * mScrollSize;
			if ((mAlignment & 1) == 1)
			{
				if ((mAlignment & 2) == 2)
					return Vector4f(position.x() - width - 2, position.y(), width, size.y());
				return Vector4f(position.x(), position.y(), width, size.y());
			}
			if ((mAlignment & 2) == 2)
				return Vector4f(position.x() + size.x() + 2, position.y(), width, size.y());
			return Vector4f(position.x() + size.x() - width, position.y(), width, size.y());
		}

		int height = screenHeight * mScrollSize;
		return Vector4f(position.x(), position.y() + size.y() - height, size.x(), height);
	}

	inline Vector2f thumb(float mMax, float mPage, float mPosition, float length, int screenSide)
	{
		int minHeight = screenSide * 0.01;
		int reference = length;
		int thumbHeight = (reference * mPage) / (mMax + 1);
		if (thumbHeight < minHeight)
			thumbHeight = minHeight;

		float top = 0;
		if (((mMax - mPage) + 1) > 0)
			top = ((reference - thumbHeight) * mPosition) / ((mMax - mPage) + 1);

		int bottom = Math::min(length, top + thumbHeight);
		return Vector2f(top, bottom - top);
	}

	struct Showing
	{
		bool mVisible = true;
		int mVisibleTime = 1500;
		int mFadeOutTime = 0;

		void update(int deltaTime)
		{
			if (mFadeOutTime > 0)
			{
				mFadeOutTime -= deltaTime;
				if (mFadeOutTime <= 0)
				{
					mVisible = false;
					mFadeOutTime = 0;
				}
			}

			if (mVisibleTime > 0)
			{
				mVisibleTime -= deltaTime;
				if (mVisibleTime <= 0)
				{
					mFadeOutTime = 350;
					mVisibleTime = 0;
				}
			}
		}

		float opacity() const
		{
			return mFadeOutTime == 0 ? 1.0 : (float)mFadeOutTime / (float)350;
		}
	};
}   // namespace OldWidgets

#endif   // ES_RUST_TESTS_REFERENCE_OLD_WIDGETS_H
