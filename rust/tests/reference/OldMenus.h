#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_MENUS_H
#define ES_RUST_TESTS_REFERENCE_OLD_MENUS_H

// The layout of ComponentGrid, ComponentList and ComponentTab before Rust. Only for the tests.

#include "math/Vector2f.h"
#include "math/Vector2i.h"

#include <algorithm>
#include <vector>

namespace OldMenus
{
	struct SizeInfo
	{
		float value;
		bool absolute;
		float compute(float size) const
		{
			return absolute ? value : value * size;
		}
	};

	struct Entry
	{
		Vector2i pos, dim;
		bool canFocus;
	};

	struct Line
	{
		Vector2f from, to;
	};

	struct Table
	{
		std::vector<SizeInfo> mColWidths, mRowHeights;
		std::vector<Entry> mCells;
		Vector2i mGridSize, mCursor;
		Vector2f mSize;

		static float length(const std::vector<SizeInfo>& sizes, float total, int index)
		{
			if (index < 0 || index >= (int)sizes.size())
				return 0;

			if (sizes[index].value != 0 || sizes[index].absolute)
				return sizes[index].compute(total);

			float free = total;
			int autoSize = 0;
			for (const auto& size : sizes)
			{
				if (size.value == 0 && !size.absolute)
					autoSize++;
				else
					free -= size.compute(total);
			}
			return free / (float)std::max(1, autoSize);
		}

		float getColWidth(int col) const
		{
			return length(mColWidths, mSize.x(), col);
		}
		float getRowHeight(int row) const
		{
			return length(mRowHeights, mSize.y(), row);
		}

		void area(const Entry& cell, Vector2f& pos, Vector2f& size) const
		{
			pos = size = Vector2f(0, 0);
			for (int x = cell.pos.x(); x < cell.pos.x() + cell.dim.x(); x++)
				size[0] += getColWidth(x);
			for (int y = cell.pos.y(); y < cell.pos.y() + cell.dim.y(); y++)
				size[1] += getRowHeight(y);
			for (int x = 0; x < cell.pos.x(); x++)
				pos[0] += getColWidth(x);
			for (int y = 0; y < cell.pos.y(); y++)
				pos[1] += getRowHeight(y);
		}

		static std::vector<Line> lines(const Vector2f& pos, const Vector2f& size, unsigned int border)
		{
			std::vector<Line> lines;
			const float right = pos.x() + size.x();
			const float bottom = pos.y() + size.y();
			if (border & 1)
				lines.push_back({ pos, Vector2f(right, pos.y()) });
			if (border & 2)
				lines.push_back({ Vector2f(pos.x(), bottom), Vector2f(right, bottom) });
			if (border & 4)
				lines.push_back({ pos, Vector2f(pos.x(), bottom) });
			if (border & 8)
				lines.push_back({ Vector2f(right, pos.y()), Vector2f(right, bottom) });
			return lines;
		}

		const Entry* getCellAt(int x, int y) const
		{
			for (const auto& it : mCells)
			{
				int xmin = it.pos.x();
				int xmax = xmin + it.dim.x();
				int ymin = it.pos.y();
				int ymax = ymin + it.dim.y();
				if (x >= xmin && y >= ymin && x < xmax && y < ymax)
					return &it;
			}
			return nullptr;
		}

		bool moveCursor(Vector2i dir)
		{
			const Vector2i origCursor = mCursor;
			const Entry* currentCursorEntry = getCellAt(mCursor.x(), mCursor.y());

			while (mCursor.x() >= 0 && mCursor.y() >= 0 && mCursor.x() < mGridSize.x() && mCursor.y() < mGridSize.y())
			{
				mCursor = mCursor + dir;
				Vector2i curDirPos = mCursor;
				while (mCursor.x() < mGridSize.x() && mCursor.y() < mGridSize.y() && mCursor.x() >= 0 && mCursor.y() >= 0)
				{
					const Entry* cursorEntry = getCellAt(mCursor.x(), mCursor.y());
					if (cursorEntry && cursorEntry->canFocus && cursorEntry != currentCursorEntry)
						return true;
					mCursor += dir;
				}
				mCursor = curDirPos;
			}

			mCursor = origCursor;
			return false;
		}
	};

	struct Item
	{
		Vector2f size, pos;
		bool resize;
	};

	// A row of ComponentList, of which the size is mSize.x() without the padding
	inline void listSize(std::vector<Item>& row, float width)
	{
		std::vector<Item*> resizeVec;
		for (auto& it : row)
		{
			if (it.resize)
				resizeVec.push_back(&it);
			else
				width -= it.size.x();
		}
		width = width / resizeVec.size();
		for (auto it : resizeVec)
			it->size.x() = width;
	}

	inline void listPosition(std::vector<Item>& row, float x, float rowHeight, float yOffset)
	{
		for (auto& it : row)
		{
			it.pos = Vector2f(x, (rowHeight - it.size.y()) / 2 + yOffset);
			x += it.size.x();
		}
	}

	inline void tabSize(std::vector<Item>& row, float height)
	{
		std::vector<Item*> resizeVec;
		for (auto& it : row)
		{
			if (it.resize)
				resizeVec.push_back(&it);
			else
				height -= it.size.y();
		}
		height = height / resizeVec.size();
		for (auto it : resizeVec)
			it->size.y() = height;
	}

	inline void tabPosition(std::vector<Item>& row, float colWidth, float xOffset)
	{
		float y = 0.0f;
		for (auto& it : row)
		{
			it.pos = Vector2f((colWidth - it.size.x()) / 2 + xOffset, y);
			y += it.size.y();
		}
	}

	inline int beforeScroll(const std::vector<bool>& selectable, int cursor, int direction, int mCursor)
	{
		int looped = cursor;
		while (cursor >= 0 && cursor < (int)selectable.size() && !selectable[cursor])
		{
			cursor += direction;
			if (cursor == looped || cursor < 0 || cursor >= (int)selectable.size())
				return mCursor;
		}
		return cursor;
	}
}   // namespace OldMenus

#endif   // ES_RUST_TESTS_REFERENCE_OLD_MENUS_H
