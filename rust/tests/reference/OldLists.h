#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_LISTS_H
#define ES_RUST_TESTS_REFERENCE_OLD_LISTS_H

// How IList, TextListComponent, ComponentList and CarouselComponent moved before Rust. Only for the tests.

#include "math/Misc.h"
#include "utils/StringUtil.h"

#include <cmath>
#include <string>
#include <vector>

namespace OldLists
{
	struct ScrollTier
	{
		int length;
		int scrollDelay;
	};

	struct ScrollTierList
	{
		const int count;
		const ScrollTier* tiers;
	};

	const ScrollTier QUICK_SCROLL_TIERS[] = { { 500, 500 }, { 2000, 114 }, { 4000, 32 }, { 0, 16 } };
	const ScrollTier SLOW_SCROLL_TIERS[] = { { 500, 500 }, { 0, 200 } };
	const ScrollTierList STYLES[] = { { 4, QUICK_SCROLL_TIERS }, { 2, SLOW_SCROLL_TIERS } };

	// loop: 0 always, 1 pause at the end, 2 never
	struct List
	{
		int mCursor = 0, mScrollTier = 0, mScrollVelocity = 0, mScrollTierAccumulator = 0, mScrollCursorAccumulator = 0;
		unsigned char mTitleOverlayOpacity = 0;
		int size = 0, style = 0, loop = 0;

		void listInput(int velocity)
		{
			const bool stops = velocity == 0 && mScrollVelocity != 0;
			mScrollVelocity = velocity;
			mScrollTier = 0;
			mScrollTierAccumulator = 0;
			mScrollCursorAccumulator = 0;
			if (!stops)
				scroll(mScrollVelocity);
		}

		void listUpdate(int deltaTime)
		{
			const ScrollTierList& mTierList = STYLES[style];
			const int dir = (mScrollTier >= mTierList.count - 1) ? 1 : -1;
			int op = mTitleOverlayOpacity + deltaTime * dir;
			if (op >= 255)
				mTitleOverlayOpacity = 255;
			else if (op <= 0)
				mTitleOverlayOpacity = 0;
			else
				mTitleOverlayOpacity = (unsigned char)op;

			if (mScrollVelocity == 0 || size < 2)
				return;

			mScrollCursorAccumulator += deltaTime;
			mScrollTierAccumulator += deltaTime;

			int scrollCount = 0;
			while (mScrollCursorAccumulator >= mTierList.tiers[mScrollTier].scrollDelay)
			{
				mScrollCursorAccumulator -= mTierList.tiers[mScrollTier].scrollDelay;
				scrollCount++;
			}

			while (mScrollTier < mTierList.count - 1 && mScrollTierAccumulator >= mTierList.tiers[mScrollTier].length)
			{
				mScrollTierAccumulator -= mTierList.tiers[mScrollTier].length;
				mScrollTier++;
			}

			for (int i = 0; i < scrollCount; i++)
				scroll(mScrollVelocity);
		}

		void scroll(int amt)
		{
			if (mScrollVelocity == 0 || size < 2)
				return;

			int cursor = mCursor + amt;
			int absAmt = amt < 0 ? -amt : amt;
			if ((loop == 1 && (mScrollTier > 0 || absAmt > 1)) || loop == 2)
			{
				if (cursor < 0)
				{
					cursor = 0;
					mScrollVelocity = 0;
					mScrollTier = 0;
				}
				else if (cursor >= size)
				{
					cursor = size - 1;
					mScrollVelocity = 0;
					mScrollTier = 0;
				}
			}
			else
			{
				while (cursor < 0)
					cursor += size;
				while (cursor >= size)
					cursor -= size;
			}
			mCursor = cursor;
		}
	};

	inline std::string letters(const std::string& source)
	{
		std::string text;
		int count = 0;
		size_t i = 0;
		while (i < source.length())
		{
			int unicode = Utils::String::chars2Unicode(source, i);
			text += Utils::String::unicode2Chars(unicode);
			if (unicode >= 0x800)
				break;
			count++;
			if (count == 2)
				break;
		}
		return text.empty() ? "??" : text;
	}

	inline void getRowRange(int entries, float height, float mCameraOffset, int mLineCount, bool isText, float rowHeight, int& first, int& end)
	{
		first = end = 0;
		if (rowHeight <= 0)
			return;
		const int start = (int)(mCameraOffset / rowHeight);
		const int rows = mLineCount > 0 ? mLineCount : (int)(height / rowHeight);
		const int padding = isText ? 0 : 2;
		first = Math::max(0, start - padding);
		end = Math::min(entries, start + rows + 1 + padding);
	}

	inline float textCamera(int entries, float height, int mCursor, float rowHeight)
	{
		float mCameraOffset = 0;
		auto totalHeight = rowHeight * (size_t)entries;
		if (totalHeight > height && mCursor < entries)
		{
			mCameraOffset = (rowHeight * mCursor) + ((rowHeight - height) / 2.0f);
			if (mCameraOffset < 0)
				mCameraOffset = 0;
			else if (mCameraOffset + height > totalHeight)
				mCameraOffset = totalHeight - height;
		}
		return mCameraOffset;
	}

	inline float menuCamera(const std::vector<float>& rows, int mCursor, float mSelectorBarOffset, float height)
	{
		float totalHeight = 0;
		for (float row : rows)
			totalHeight += row;

		float mCameraOffset = 0;
		if (totalHeight > height && mCursor < (int)rows.size())
		{
			float target = mSelectorBarOffset + rows.at(mCursor) / 2 - (height / 2);
			unsigned int i = 0;
			while (mCameraOffset < target && i < rows.size())
			{
				mCameraOffset += rows.at(i);
				i++;
			}
			if (mCameraOffset < 0)
				mCameraOffset = 0;
			else if (mCameraOffset + height > totalHeight)
				mCameraOffset = totalHeight - height;
		}
		return mCameraOffset;
	}

	inline bool drag(float& mCameraOffset, int by, float yOffset, float height)
	{
		yOffset -= height;
		if (yOffset <= 0)
			return false;
		mCameraOffset += by;
		if (mCameraOffset < 0)
			mCameraOffset = 0;
		if (mCameraOffset > yOffset)
			mCameraOffset = yOffset;
		return true;
	}

	inline float nearest(float startPos, float target, float posMax)
	{
		float endPos = target;
		float dist = std::abs(endPos - startPos);
		if (std::abs(target + posMax - startPos) < dist)
			endPos = target + posMax;
		if (std::abs(target - posMax - startPos) < dist)
			endPos = target - posMax;
		return endPos;
	}

	inline float slide(float startPos, float endPos, float posMax, float t)
	{
		float f = Math::lerp(startPos, endPos, Math::easeOutQuint(t));
		if (f < 0)
			f += posMax;
		if (f >= posMax)
			f -= posMax;
		return f;
	}

	inline int moveCursorFast(int mCursor, bool forward, int sz)
	{
		int value = mCursor;
		int count = forward ? 10 : -10;
		if (count >= sz)
			return value;
		value += count;
		if (value < 0)
			value += sz;
		if (value >= sz)
			value -= sz;
		return value;
	}

	inline int dragCarousel(float& mCamOffset, int by, float length, int mMaxLogoCount, bool wheel, int itemCount)
	{
		float speed = 100.0f;
		if (mMaxLogoCount > 1)
			speed = length / mMaxLogoCount;
		if (wheel)
			speed *= 2;
		mCamOffset += by / speed;

		if (mCamOffset < 0)
			mCamOffset += itemCount;
		else if (mCamOffset >= itemCount)
			mCamOffset = mCamOffset - (float)itemCount;

		int offset = (int)Math::round(mCamOffset);
		if (offset < 0)
			offset += (int)itemCount;
		else if (offset >= (int)itemCount)
			offset -= (int)itemCount;
		return offset;
	}
}   // namespace OldLists

#endif   // ES_RUST_TESTS_REFERENCE_OLD_LISTS_H
