#pragma once
// The C++ code that es-utils/src/menu_strip.rs and menu_strip_drawing.rs replaced: ComponentList (Render, RowBackground,
// Separators, HitTest, Input, Mouse, Selection) and ComponentTab. The components of the rows are only their lengths, and
// what was drawn is written down.

#include "WidgetRecorder.h"
#include "math/Misc.h"
#include "math/Transform4x4f.h"
#include "math/Vector2f.h"

#include <vector>

namespace OldMenuStrip
{
	struct Row
	{
		float length;
		bool selectable;
		bool group;
	};

	struct Style
	{
		unsigned int selectorColor;
		unsigned int selectorGradientColor;
		unsigned int bgColor;
		unsigned int separatorColor;
		unsigned int groupSeparatorColor;
		bool selectorGradientHorz;
	};

	struct Strip
	{
		std::vector<Row> mEntries;
		Vector2f mSize;
		Style style = {};
		int mCursor = 0;
		int mHotRow = -1;
		int mPressedRow = -1;
		int mPressedY = -1;
		bool mIsDragging = false;
		bool mFocused = false;
		bool mReadOnly = false;
		float mSelectorBarOffset = 0;
		float mCameraOffset = 0;
		std::vector<Drawing> drawings;

		float total() const
		{
			float height = 0;
			for (const auto& entry : mEntries)
				height += entry.length;
			return height;
		}

		void updateSelector()
		{
			mSelectorBarOffset = 0;
			for (int i = 0; i < mCursor; i++)
				mSelectorBarOffset += mEntries.at(i).length;
		}

		static unsigned int fade(unsigned int color, float opacity)
		{
			return (color & 0xFFFFFF00u) | (unsigned char)((color & 0xFFu) * opacity);
		}

		void matrix(const Transform4x4f& trans)
		{
			drawings.push_back({ 'm', { trans.translation().x(), trans.translation().y() }, {} });
		}
		void rect(float x, float y, float w, float h, unsigned int color)
		{
			drawings.push_back({ 'r', { x, y, w, h }, { color } });
		}
		void gradient(float x, float y, float w, float h, unsigned int color, unsigned int end, bool horizontal, EsBlend blend)
		{
			drawings.push_back({ 'g', { x, y, w, h, static_cast<float>(horizontal), static_cast<float>(blend) }, { color, end } });
		}
		void clip(const Transform4x4f& trans)
		{
			Vector3f dim(mSize.x(), mSize.y(), 0);
			dim = trans * dim - trans.translation();
			const int area[] = { (int)trans.translation().x(), (int)trans.translation().y(), (int)Math::round(dim.x()), (int)Math::round(dim.y() + 1) };
			drawings.push_back({ '[', { (float)area[0], (float)area[1], (float)area[2], (float)area[3] }, {} });
		}
		void children(const Transform4x4f& trans)
		{
			drawings.push_back({ 'c', { trans.translation().x(), trans.translation().y() }, {} });
		}
	};

	struct List : Strip
	{
		void updateCameraOffset()
		{
			const float totalHeight = total();
			mCameraOffset = 0;
			if (totalHeight > mSize.y() && mCursor < (int)mEntries.size())
			{
				float target = mSelectorBarOffset + mEntries.at(mCursor).length / 2 - (mSize.y() / 2);
				unsigned int i = 0;
				while (mCameraOffset < target && i < mEntries.size())
				{
					mCameraOffset += mEntries.at(i).length;
					i++;
				}
				if (mCameraOffset < 0)
					mCameraOffset = 0;
				else if (mCameraOffset + mSize.y() > totalHeight)
					mCameraOffset = totalHeight - mSize.y();
			}
		}

		template <typename Contains>
		void hitTest(const Contains& contains)
		{
			mHotRow = -1;
			float ry = 0;
			for (unsigned int i = 0; i < mEntries.size(); i++)
			{
				auto& entry = mEntries.at(i);
				float rowHeight = entry.length;
				if (entry.selectable && ry - mCameraOffset + rowHeight >= 0)
				{
					if (contains(0.0f, ry - mCameraOffset, mSize.x(), rowHeight))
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

		bool onMouseWheel(int delta)
		{
			int newCursor = mCursor - delta;
			if (newCursor < 0)
				newCursor = 0;
			if (newCursor >= (int)mEntries.size())
				newCursor = mEntries.size() - 1;
			while (newCursor >= 0 && newCursor < (int)mEntries.size() && !mEntries[newCursor].selectable)
				newCursor += delta > 0 ? -1 : 1;
			if (newCursor >= 0 && newCursor < (int)mEntries.size() && newCursor != mCursor)
			{
				mCursor = newCursor;
				return true;
			}
			return false;
		}

		void press(int y)
		{
			if (mHotRow >= 0)
			{
				float camOffset = mCameraOffset;
				mCursor = mHotRow;
				updateSelector();
				updateCameraOffset();
				mCameraOffset = camOffset;
				mPressedRow = mHotRow;
			}
			mIsDragging = false;
			mPressedY = y;
		}

		bool release()
		{
			auto row = mPressedRow;
			mPressedRow = -1;
			mPressedY = -1;
			auto dragging = mIsDragging;
			mIsDragging = false;
			return !dragging && row == mHotRow && mCursor == row;
		}

		void drag(int y)
		{
			if (mPressedY == -1)
				return;
			mIsDragging = true;
			mHotRow = -1;
			float yOffset = total() - mSize.y();
			if (yOffset <= 0)
				return;
			mCameraOffset += mPressedY - y;
			if (mCameraOffset < 0)
				mCameraOffset = 0;
			if (mCameraOffset > yOffset)
				mCameraOffset = yOffset;
			mPressedY = y;
		}

		// Gives how each row on the screen was written
		std::vector<std::pair<int, EsRowLook>> render(Transform4x4f trans, unsigned char alpha, bool debugMouse)
		{
			std::vector<std::pair<int, EsRowLook>> looks;
			if (mEntries.empty())
				return looks;

			float opacity = alpha / 255.0;
			clip(trans);
			trans.translate(Vector3f(0, -Math::round(mCameraOffset), 0));

			float y = 0;
			std::vector<float> rowHeights(mEntries.size(), -1.0f);
			std::vector<bool> rowGroups(mEntries.size(), false);
			for (unsigned int i = 0; i < mEntries.size(); i++)
			{
				auto& entry = mEntries.at(i);
				float rowHeight = entry.length;
				rowHeights[i] = rowHeight;
				rowGroups[i] = entry.group;
				if (y - mCameraOffset + rowHeight >= 0)
				{
					renderBackground(trans, y, rowHeight, opacity, !mReadOnly && mFocused && entry.selectable && (int)i == mCursor, !mReadOnly && (int)i == mHotRow);

					if (!mReadOnly && debugMouse && (int)i == mHotRow)
						looks.emplace_back(i, ES_ROW_POINTED);
					else if (entry.group)
						looks.emplace_back(i, ES_ROW_GROUP);
					else
						looks.emplace_back(i, !mReadOnly && entry.selectable && mFocused && (int)i == mCursor ? ES_ROW_SELECTED : ES_ROW_NORMAL);
				}
				y += rowHeight;
				if (y - mCameraOffset > mSize.y())
					break;
			}
			children(trans);
			renderSeparators(trans, rowHeights, rowGroups, opacity);
			drawings.push_back({ ']', {}, {} });
			return looks;
		}

		void renderBackground(const Transform4x4f& trans, float y, float rowHeight, float opacity, bool selected, bool hot)
		{
			const unsigned int selectorColor = style.selectorColor;
			const unsigned int selectorGradientColor = style.selectorGradientColor;
			if (selected && selectorColor != style.bgColor && (selectorColor & 0xFFu) != 0)
			{
				matrix(trans);
				gradient(0.0f, mSelectorBarOffset, mSize.x(), rowHeight, fade(selectorColor, opacity), fade(selectorGradientColor, opacity), style.selectorGradientHorz, ES_BLEND_NORMAL);
			}
			if (hot)
			{
				matrix(trans);
				constexpr float hotOpacity = 0.1f;
				gradient(0.0f, y, mSize.x(), rowHeight,
				    (selectorColor & 0xFFFFFF00u) | (unsigned char)((selectorColor & 0xFFu) * opacity * hotOpacity),
				    (selectorGradientColor & 0xFFFFFF00u) | (unsigned char)((selectorGradientColor & 0xFFu) * opacity * hotOpacity),
				    style.selectorGradientHorz, ES_BLEND_NORMAL);
			}
		}

		void renderSeparators(const Transform4x4f& trans, const std::vector<float>& rowHeights, const std::vector<bool>& groups, float opacity)
		{
			const unsigned int separatorColor = style.separatorColor;
			const unsigned int groupSeparatorColor = style.groupSeparatorColor;
			if (separatorColor == 0 && groupSeparatorColor == 0)
				return;

			matrix(trans);
			bool prevIsGroup = false;
			float y = 0;
			for (unsigned int i = 0; i < rowHeights.size(); i++)
			{
				auto height = rowHeights[i];
				if (height >= 0)
				{
					if (y - mCameraOffset + height >= 0)
					{
						if (prevIsGroup && groupSeparatorColor != separatorColor)
							rect(0.0f, y - 2.0f, mSize.x(), 1.0f, fade(groupSeparatorColor, opacity));
						else if (separatorColor != 0)
							rect(0.0f, y, mSize.x(), 1.0f, fade(separatorColor, opacity));
					}
					y += height;
					if (y - mCameraOffset > mSize.y())
						break;
				}
				prevIsGroup = groups[i];
			}
			rect(0.0f, y, mSize.x(), 1.0f, fade(separatorColor, opacity));
		}
	};

	struct Tabs : Strip
	{
		void updateCameraOffset()
		{
			const float totalWidth = mSize.x();
			if (mCursor >= 0 && mCursor < (int)mEntries.size())
			{
				int right = mSelectorBarOffset + mEntries.at(mCursor).length;
				if (right > totalWidth)
					mCameraOffset = right - totalWidth;
				else
					mCameraOffset = 0;
			}
			else
				mCameraOffset = 0;
		}

		template <typename Contains>
		void hitTest(const Contains& contains)
		{
			mHotRow = -1;
			float rx = 0;
			for (unsigned int i = 0; i < mEntries.size(); i++)
			{
				float tabWidth = mEntries.at(i).length;
				if (rx - mCameraOffset + tabWidth >= 0)
				{
					if (contains(rx - mCameraOffset, 0.0f, tabWidth, mSize.y()))
					{
						mHotRow = i;
						break;
					}
				}
				rx += tabWidth;
				if (rx - mCameraOffset > mSize.x())
					break;
			}
		}

		// Gives the end of the tabs that were drawn
		int render(Transform4x4f trans, float screenWidth)
		{
			if (mEntries.empty())
				return 0;

			const float SELECTOR_PX = screenWidth * 0.0025f;
			const unsigned int selectorColor = style.selectorColor;
			const unsigned int bgColor = style.bgColor;
			clip(trans);
			trans.translate(Vector3f(-Math::round(mCameraOffset), 0, 0));

			float x = 0;
			int end = 0;
			for (unsigned int i = 0; i < mEntries.size(); i++)
			{
				float tabWidth = mEntries.at(i).length;
				if ((int)i == mHotRow)
				{
					matrix(trans);
					rect(x, 0.0f, tabWidth, mSize.y(), 0x00000010);
				}
				end = i + 1;
				x += tabWidth;
				if (x - mCameraOffset > mSize.x())
					break;
			}
			children(trans);

			matrix(trans);
			const float selectedTabWidth = mEntries.at(mCursor).length;
			if ((selectorColor != bgColor) && ((selectorColor & 0xFF) != 0x00))
			{
				const float top = mFocused ? 0.0f : mSize.y() - SELECTOR_PX;
				const float height = mFocused ? mSize.y() : SELECTOR_PX;
				gradient(mSelectorBarOffset, top, selectedTabWidth, height, bgColor, bgColor, true, ES_BLEND_ERASE);
				gradient(mSelectorBarOffset, top, selectedTabWidth, height, selectorColor, selectorColor, style.selectorGradientHorz, ES_BLEND_ADD);
			}

			matrix(trans);
			x = 0;
			for (unsigned int i = 0; i < mEntries.size(); i++)
			{
				rect(x, 0.0f, 1.0f, mSize.y(), style.separatorColor);
				x += mEntries.at(i).length;
			}
			rect(x, 0.0f, 1.0f, mSize.y(), style.separatorColor);
			drawings.push_back({ ']', {}, {} });
			return end;
		}
	};
}   // namespace OldMenuStrip
