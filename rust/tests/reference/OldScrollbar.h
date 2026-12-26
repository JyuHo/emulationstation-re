#pragma once

// ScrollbarComponent before Rust, with the drawing written down. Only for the tests.

#include "OldWidgets.h"

#include <vector>

namespace OldScrollbar
{
	// What was asked of the renderer: 'm' for the matrix, 'r' for a rectangle, 'o' for one with round corners
	struct Drawing
	{
		char kind;
		std::vector<float> numbers;
		unsigned int color;

		bool operator==(const Drawing&) const = default;
	};

	struct Bar
	{
		float mMin = 0;
		float mMax = 0;
		float mPage = 1;
		float mPosition = 0;
		float mCornerSize = 0.01;
		float mScrollSize = 0.008;
		unsigned int mColor = 0;
		int mAlignment = 0;
		bool mVertical = true;
		bool mEnabled = false;
		bool mVisible = true;
		int mVisibleTime = 0;
		int mFadeOutTime = 0;
		Vector2f mCorner;
		Vector2f mSize;

		void setContainerBounds(const Vector2f& position, const Vector2f& size, int screenWidth, int screenHeight, bool vertical)
		{
			mVertical = vertical;
			const Vector4f place = OldWidgets::placeBar(mAlignment, position, size, screenWidth, screenHeight, mScrollSize, mVertical);
			mCorner = Vector2f(place.x(), place.y());
			mSize = Vector2f(place.z(), place.w());
		}

		void onCursorChanged()
		{
			if (!mEnabled)
				return;

			mVisible = true;
			mVisibleTime = 1500;
			mFadeOutTime = 0;
		}

		void setScrollPosition(float position)
		{
			if (mPosition == position)
				return;

			mPosition = position;
			onCursorChanged();
		}

		void update(int deltaTime)
		{
			if (!mEnabled)
				return;

			if (mFadeOutTime > 0)
			{
				mFadeOutTime -= deltaTime;
				if (mFadeOutTime <= 0)
				{
					mFadeOutTime = 0;
					mVisible = false;
				}
			}

			if (mVisibleTime > 0)
			{
				mVisibleTime -= deltaTime;
				if (mVisibleTime <= 0)
				{
					mVisibleTime = 0;
					mFadeOutTime = 350;
				}
			}
		}

		// The parent only moves it, and nothing turns it
		std::vector<Drawing> render(const Vector2f& parent, int screenWidth, int screenHeight, bool isOnScreen) const
		{
			if (!mEnabled || !mVisible || mMin == mMax || mColor == 0)
				return {};

			if (mPage >= mMax)
				return {};

			if (!isOnScreen)
				return {};

			const Vector2f thumb = OldWidgets::thumb(mMax, mPage, mPosition, mVertical ? mSize.y() : mSize.x(), mVertical ? screenWidth : screenHeight);

			const float radius = (mVertical ? mSize.x() : mSize.y()) * mCornerSize;
			const float opacity = mFadeOutTime == 0 ? 1.0f : mFadeOutTime / 350.0f;
			const unsigned int color = (mColor & 0xFFFFFF00) | (unsigned char)((mColor & 0xFF) * opacity);

			std::vector<Drawing> result = { { 'm', { parent.x() + mCorner.x(), parent.y() + mCorner.y() }, 0 } };
			std::vector<float> area = { 0, thumb.x(), mSize.x(), thumb.y() };
			if (!mVertical)
				area = { thumb.x(), 0, thumb.y(), mSize.y() };

			if (mCornerSize == 0 || mSize.x() < radius / 2.0)
				result.push_back({ 'r', area, color });
			else
			{
				area.push_back(radius);
				result.push_back({ 'o', area, color });
			}
			return result;
		}
	};
}   // namespace OldScrollbar
