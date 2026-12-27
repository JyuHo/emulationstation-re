#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_GRID_H
#define ES_RUST_TESTS_REFERENCE_OLD_GRID_H

// The measures and the moves of ImageGridComponent before Rust. Only for the tests.

#include "math/Misc.h"
#include "math/Vector2f.h"
#include "math/Vector2i.h"
#include "math/Vector4f.h"

#include <algorithm>
#include <utility>

#define EXTRAITEMS 2

namespace OldGrid
{
	enum CenterSelection
	{
		FULL,
		PARTIAL,
		NEVER
	};

	struct Grid
	{
		Vector2f mSize, mMargin, mTileSize, mAutoLayout;
		Vector4f mPadding;
		Vector2i mGridDimension;
		bool vertical, bands, mLastRowPartial, mScrollLoop;
		float mGroupHeaderHeight, mGroupSpacing, mCameraOffset, mTotalHeight;
		int mStartPosition, mCursor, mLastCursor, entries;
		CenterSelection mCenterSelection;

		bool isVertical() const
		{
			return vertical;
		}
		float dimOpposite() const
		{
			return Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());
		}
		float dimScrollable() const
		{
			return isVertical() ? mGridDimension.y() - 2 * EXTRAITEMS : mGridDimension.x() - 2 * EXTRAITEMS;
		}
		float tileDist() const
		{
			return isVertical() ? (mTileSize + mMargin).y() : (mTileSize + mMargin).x();
		}

		void calcGridDimension()
		{
			Vector2f gridDimension = (mSize + mMargin) / (mTileSize + mMargin);
			if (mAutoLayout.x() != 0 && mAutoLayout.y() != 0)
				gridDimension = mAutoLayout;

			mLastRowPartial = Math::floorf(gridDimension.y()) != gridDimension.y();
			mGridDimension = Vector2i((int)gridDimension.x(), Math::ceilf(gridDimension.y()));

			if (isVertical())
				mGridDimension.y() += 2 * EXTRAITEMS;
			else
				mGridDimension.x() += 2 * EXTRAITEMS;

			if (mAutoLayout.x() != 0 && mAutoLayout.y() != 0)
			{
				auto x = (mSize.x() - (mMargin.x() * (mAutoLayout.x() - 1)) - mPadding.x() - mPadding.z()) / (int)mAutoLayout.x();
				auto y = (mSize.y() - (mMargin.y() * (mAutoLayout.y() - 1)) - mPadding.y() - mPadding.w()) / (int)mAutoLayout.y();

				if (bands)
				{
					const float ratio = (y > 0) ? x / y : 1.0f;
					const float rows = (float)(int)mAutoLayout.y();
					const float availableW = mSize.x() - mPadding.x() - mPadding.z();
					const float availableH = mSize.y() - mPadding.y() - mPadding.w();

					y = (availableH - rows * mGroupHeaderHeight - (rows - 1) * (mMargin.y() + mGroupSpacing)) / rows;
					y = Math::max(1.0f, y);

					auto tmpY = (availableH - (rows - 1) * mMargin.y()) / rows;
					x = Math::min(tmpY * ratio, availableW);
					mGridDimension.x() = Math::max(1, (int)Math::floorf((availableW + mMargin.x()) / (x + mMargin.x())));
				}

				mTileSize = Vector2f(x, y);
			}
		}

		void updateStart()
		{
			const float dimScrollable = this->dimScrollable();
			const float dimOpposite = this->dimOpposite();
			int centralCol = (int)(dimScrollable - 0.5) / 2;
			int maxCentralCol = (int)(dimScrollable) / 2;
			int oldCol = (mLastCursor / dimOpposite);
			int col = (mCursor / dimOpposite);
			int lastCol = ((entries - 1) / dimOpposite);
			int lastScroll = std::max(0, (int)(lastCol + 1 - dimScrollable));
			int firstVisibleCol = mStartPosition / dimOpposite;

			if (mCenterSelection == CenterSelection::NEVER)
			{
				if (col == 0)
					mStartPosition = 0;
				if (col < firstVisibleCol)
					mStartPosition = col * dimOpposite;
				else if (col >= firstVisibleCol + dimScrollable)
					mStartPosition = (col - dimScrollable + 1) * dimOpposite;
			}
			else
			{
				if ((col < centralCol || (col == 0 && col == centralCol)) && mCenterSelection == CenterSelection::PARTIAL)
					mStartPosition = 0;
				else if ((col - centralCol) > lastScroll && mCenterSelection == CenterSelection::PARTIAL && !mScrollLoop)
					mStartPosition = lastScroll * dimOpposite;
				else if ((maxCentralCol != centralCol && col == firstVisibleCol + maxCentralCol) || col == firstVisibleCol + centralCol)
				{
					if (col == firstVisibleCol + maxCentralCol)
						mStartPosition = (col - maxCentralCol) * dimOpposite;
					else
						mStartPosition = (col - centralCol) * dimOpposite;
				}
				else
				{
					if (oldCol == firstVisibleCol + maxCentralCol)
						mStartPosition = (col - maxCentralCol) * dimOpposite;
					else
						mStartPosition = (col - centralCol) * dimOpposite;
				}
			}
		}

		float camera() const
		{
			return tileDist() * (mStartPosition / dimOpposite());
		}

		Vector2i getVisibleRange() const
		{
			int dimExt = isVertical() ? mGridDimension.y() : mGridDimension.x();
			int dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());
			int position = mCameraOffset / tileDist() * dimOpposite;
			int startIndex = position - EXTRAITEMS * dimOpposite;
			return Vector2i(startIndex, startIndex + dimExt * dimOpposite);
		}

		float totalHeight() const
		{
			int totalCols = Math::max(0, entries - 1) / (int)dimOpposite();
			return Math::max(0.0f, tileDist() * (totalCols - 1));
		}

		float turn() const
		{
			int totalCols = ((Math::max(0, entries - 1)) / dimOpposite());
			return tileDist() * (totalCols + 1);
		}

		int middle() const
		{
			return ((mCameraOffset + tileDist() * dimScrollable() / 2.0f) * dimOpposite()) / tileDist();
		}

		void drag(int by)
		{
			mCameraOffset += by;
			if (mCenterSelection == CenterSelection::NEVER)
			{
				if (mCameraOffset < 0)
					mCameraOffset = 0;
				if (mCameraOffset > mTotalHeight)
					mCameraOffset = mTotalHeight;
				return;
			}

			float min = tileDist() * (float)(int)(dimScrollable() / 2);
			int totalToScroll = mTotalHeight + tileDist();
			if (mScrollLoop)
			{
				// C++ compared with totalToScroll - min: what the first move did, the second one undid
				const float all = totalToScroll + tileDist();
				if (mCameraOffset < -min)
					mCameraOffset += all;
				else if (mCameraOffset > all - min)
					mCameraOffset -= all;
			}
			else
			{
				if (mCameraOffset < -min)
					mCameraOffset = -min;
				if (mCameraOffset > mTotalHeight)
					mCameraOffset = mTotalHeight;
			}
		}

		int wheel(int delta) const
		{
			auto newCursor = mCursor - delta * dimOpposite();
			if (mScrollLoop)
			{
				if (newCursor < 0)
					newCursor += entries;
				else if (newCursor >= entries)
					newCursor -= entries;
			}
			else
			{
				if (newCursor < 0)
					newCursor = 0;
				else if (newCursor >= entries)
					newCursor = entries - 1;
			}
			return newCursor;
		}

		Vector2i cell(int i) const
		{
			const int across = (int)dimOpposite();
			int X = i % across;
			int Y = i / across;
			if (i < 0)
			{
				X = (i + entries - 1) % across;
				Y = ((i + entries - 1) / across) - ((entries - 1) / across);
			}
			if (!isVertical())
				std::swap(X, Y);
			return Vector2i(X, Y);
		}

		int looped(int i) const
		{
			const int across = (int)dimOpposite();
			int min = across == 1 ? 0 : (entries % across) - across;
			int max = entries - min;
			if (i < min)
			{
				while (i < min)
					i += max;
			}
			else if (i >= max)
			{
				while (i >= max)
					i -= max;
			}
			return i < 0 || i >= entries ? -1 : i;
		}
	};
}   // namespace OldGrid

#endif   // ES_RUST_TESTS_REFERENCE_OLD_GRID_H
