#pragma once
// The C++ code that es-utils/src/text_list.rs replaced: TextListComponent (Render, Range, Items, Input, Mouse). The texts
// are only their sizes, and what was drawn is written down.

#include "OldLists.h"
#include "OldText.h"
#include "WidgetRecorder.h"
#include "math/Misc.h"
#include "math/Transform4x4f.h"
#include "math/Vector2f.h"

#include <vector>

namespace OldTextList
{
	struct Text
	{
		int row;
		unsigned int color;
		unsigned int bonus;
		bool hasBonus;
		Vector2f place;
		bool repeated;
		float again;
	};

	struct List
	{
		int count = 0;
		Vector2f mSize;
		int mCursor = 0;
		float mCameraOffset = 0;
		OldText::State mMarquee;

		int mLineCount = -1;
		int mAlignment = 1;   // left, center, right
		float mHorizontalMargin = 0;
		float fontHeight = 0;
		float mLineSpacing = 1.5f;
		float mSelectorHeight = 0;
		float mSelectorOffsetY = 0;
		unsigned int mSelectorColor = 0x000000FF;
		unsigned int mSelectorColorEnd = 0x000000FF;
		bool mSelectorColorGradientHorizontal = true;
		unsigned int mSelectedColor = 0;
		unsigned int mBonusColor = 0;
		bool mHasBonusColor = false;
		unsigned int mBonusSelectedColor = 0;
		bool mHasBonusSelectedColor = false;
		unsigned int mColors[2] = { 0x0000FFFF, 0x00FF00FF };
		bool hasTemplates = false;

		int mHotRow = -1;
		int mPressedRow = -1;
		int mPressedY = -1;
		int mTimeHoldingButton = -1;

		std::vector<Drawing> drawings;
		std::vector<Text> texts;
		std::vector<std::pair<int, float>> tops;

		float getRowHeight() const
		{
			return mLineCount > 0 ? (mSize.y() / (float)mLineCount) : (fontHeight * mLineSpacing);
		}

		void updateCameraOffset()
		{
			mCameraOffset = OldLists::textCamera(count, mSize.y(), mCursor, getRowHeight());
		}

		void onCursorChanged()
		{
			mMarquee = {};
			updateCameraOffset();
		}

		void getRowRange(int& first, int& end) const
		{
			OldLists::getRowRange(count, mSize.y(), mCameraOffset, mLineCount, !hasTemplates, getRowHeight(), first, end);
		}

		bool hold(int deltaTime)
		{
			if (mTimeHoldingButton >= 0)
			{
				mTimeHoldingButton += deltaTime;
				if (mTimeHoldingButton >= 1000)
				{
					mTimeHoldingButton = -1;
					mHotRow = -1;
					mPressedY = -1;
					return true;
				}
			}
			return false;
		}

		template <typename Contains>
		void hitTest(const Contains& contains)
		{
			mHotRow = -1;
			float ry = 0;
			float rowHeight = getRowHeight();
			for (int i = 0; i < count; i++)
			{
				if (ry - mCameraOffset + rowHeight >= 0)
				{
					if (contains(ry - mCameraOffset, rowHeight))
					{
						mHotRow = i;
						break;
					}
				}
				ry += rowHeight;
				if (ry - mCameraOffset > mSize.y())
					break;
			}
		}

		void press(int y)
		{
			mTimeHoldingButton = -1;
			if (mHotRow == mCursor)
				mPressedRow = mHotRow;
			else
				mPressedRow = -1;
			if (mHotRow >= 0)
			{
				float camOffset = mCameraOffset;
				mCursor = mHotRow;
				onCursorChanged();
				mCameraOffset = camOffset;
				mTimeHoldingButton = 0;
			}
			mPressedY = y;
		}

		bool release()
		{
			auto row = mPressedRow;
			mPressedRow = -1;
			mPressedY = -1;
			mTimeHoldingButton = -1;
			return row == mHotRow && mCursor == row;
		}

		void drag(int y)
		{
			if (mPressedY == -1)
				return;
			mTimeHoldingButton = -1;
			mHotRow = -1;
			if (OldLists::drag(mCameraOffset, mPressedY - y, getRowHeight() * count, mSize.y()))
				mPressedY = y;
		}

		void bar(const Transform4x4f& trans, float y, float height, float opacity, float part)
		{
			drawings.push_back({ 'm', { trans.translation().x(), trans.translation().y() }, {} });
			const auto fade = [&](unsigned int color)
			{ return (color & 0xFFFFFF00) | (unsigned char)((color & 0xFF) * opacity * part); };
			drawings.push_back({ 'g', { 0.0f, y + mSelectorOffsetY, mSize.x(), height, static_cast<float>(mSelectorColorGradientHorizontal), static_cast<float>(ES_BLEND_NORMAL) }, { fade(mSelectorColor), fade(mSelectorColorEnd) } });
		}

		void render(const Transform4x4f& trans, unsigned char alpha, bool isOnScreen, bool debug, const std::vector<Vector2f>& sizes)
		{
			if (count == 0 || !isOnScreen)
				return;

			if (debug)
			{
				drawings.push_back({ 'm', { trans.translation().x(), trans.translation().y() }, {} });
				drawings.push_back({ 'r', { 0.0f, 0.0f, mSize.x(), mSize.y() }, { 0xFF000033 } });
			}

			float opacity = alpha / 255.0;
			float entrySize = getRowHeight();
			int startEntry, lastEntry;
			getRowRange(startEntry, lastEntry);
			drawings.push_back({ '[', { Math::round(trans.translation().x()), Math::round(trans.translation().y()), Math::round(mSize.x()), Math::round(mSize.y()) }, {} });

			float y = startEntry * entrySize - mCameraOffset;
			for (int i = startEntry; i < lastEntry; i++)
			{
				tops.emplace_back(i, y);
				const Vector2f& size = sizes[i % sizes.size()];
				Text text = { i, 0, 0, false, Vector2f(0, 0), false, 0 };
				if (mCursor == i && mSelectedColor)
					text.color = mSelectedColor;
				else
					text.color = mColors[i % 2];

				if (mCursor == i && mHasBonusSelectedColor)
				{
					text.hasBonus = true;
					text.bonus = mBonusSelectedColor;
				}
				else if (mHasBonusColor)
				{
					text.hasBonus = true;
					text.bonus = mBonusColor;
				}

				Vector3f offset(0, y, 0);
				if (mLineCount > 0)
					offset[1] += (int)((entrySize - size.y()) / 2);
				switch (mAlignment)
				{
				case 0:
					offset[0] = mHorizontalMargin;
					break;
				case 1:
					offset[0] = (int)((mSize.x() - size.x()) / 2);
					if (offset[0] < mHorizontalMargin)
						offset[0] = mHorizontalMargin;
					break;
				case 2:
					offset[0] = (mSize.x() - size.x());
					offset[0] -= mHorizontalMargin;
					if (offset[0] < mHorizontalMargin)
						offset[0] = mHorizontalMargin;
					break;
				}

				text.place = Vector2f(offset.x(), offset.y());
				if ((mCursor == i) && (mMarquee.offset > 0))
					text.place.x() = offset.x() - (float)mMarquee.offset;

				if (mCursor == i)
					bar(trans, y, mSelectorHeight, opacity, 1.0f);
				else if (i == mHotRow)
					bar(trans, y, entrySize, opacity, 0.1f);

				if (mCursor == i && mMarquee.offset2 < 0)
				{
					text.repeated = true;
					text.again = offset.x() - (float)mMarquee.offset2;
				}
				texts.push_back(text);

				y += entrySize;
				if (!hasTemplates && y > mSize.y())
					break;
			}
			drawings.push_back({ ']', {}, {} });
		}
	};
}   // namespace OldTextList
