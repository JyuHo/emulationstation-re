#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_GRID_GROUPS_H
#define ES_RUST_TESTS_REFERENCE_OLD_GRID_GROUPS_H

// The groups of ImageGridComponent and the order of its tiles before Rust. Only for the tests.

#include "math/Misc.h"
#include "math/Vector2f.h"
#include "math/Vector2i.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <numeric>
#include <string>
#include <unordered_map>
#include <vector>

#define EXTRAITEMS 2

struct ImageGridSortKey
{
	std::string text;
	double number = 0;
	bool isNumber = false;
};

inline ImageGridSortKey makeImageGridSortKey(const std::string& text)
{
	ImageGridSortKey key;
	key.text = text;

	if (!text.empty() && (std::isdigit((unsigned char)text[0]) || text[0] == '-' || text[0] == '+' || text[0] == '.'))
	{
		char* end = nullptr;
		double value = std::strtod(text.c_str(), &end);
		if (end != text.c_str() && *end == '\0')
		{
			key.number = value;
			key.isNumber = true;
		}
	}

	return key;
}

// "Natural" order: "Game 2" < "Game 10", case-insensitive (ASCII)
inline int compareImageGridNatural(const std::string& a, const std::string& b)
{
	size_t i = 0, j = 0;
	while (i < a.size() && j < b.size())
	{
		if (std::isdigit((unsigned char)a[i]) && std::isdigit((unsigned char)b[j]))
		{
			size_t si = i, sj = j;
			while (si < a.size() && a[si] == '0')
				si++;
			while (sj < b.size() && b[sj] == '0')
				sj++;

			size_t ei = si, ej = sj;
			while (ei < a.size() && std::isdigit((unsigned char)a[ei]))
				ei++;
			while (ej < b.size() && std::isdigit((unsigned char)b[ej]))
				ej++;

			const size_t li = ei - si, lj = ej - sj;
			if (li != lj)
				return li < lj ? -1 : 1;

			int c = a.compare(si, li, b, sj, lj);
			if (c != 0)
				return c < 0 ? -1 : 1;

			i = ei;
			j = ej;
		}
		else
		{
			int ca = std::toupper((unsigned char)a[i]);
			int cb = std::toupper((unsigned char)b[j]);
			if (ca != cb)
				return ca < cb ? -1 : 1;

			i++;
			j++;
		}
	}

	if (i < a.size())
		return 1;
	if (j < b.size())
		return -1;
	return 0;
}

inline int compareImageGridSortKeys(const ImageGridSortKey& a, const ImageGridSortKey& b)
{
	if (a.isNumber && b.isNumber)
		return a.number < b.number ? -1 : (a.number > b.number ? 1 : 0);

	return compareImageGridNatural(a.text, b.text);
}

namespace OldGridGroups
{
	struct Entry
	{
		std::string group, value;
		int sourceIndex;
	};

	struct Order
	{
		std::vector<std::string> mGroupsAtStart, mGroupsAtEnd;
		bool grouped, mGroupSortByLabel, hasSort, mSortDescending;

		static int findGroupLabel(const std::vector<std::string>& labels, const std::string& label)
		{
			for (int i = 0; i < (int)labels.size(); i++)
			{
				const std::string& pinned = labels[i];
				if (pinned.size() != label.size())
					continue;

				bool same = true;
				for (size_t c = 0; c < label.size() && same; c++)
					same = std::toupper((unsigned char)pinned[c]) == std::toupper((unsigned char)label[c]);

				if (same)
					return i;
			}

			return -1;
		}
		int getGroupAtStartIndex(const std::string& label) const
		{
			return findGroupLabel(mGroupsAtStart, label);
		}
		int getGroupAtEndIndex(const std::string& label) const
		{
			return findGroupLabel(mGroupsAtEnd, label);
		}

		std::vector<int> arrange(const std::vector<Entry>& mEntries) const
		{
			const int count = (int)mEntries.size();

			std::vector<int> ranks(count, 0);

			if (grouped)
			{
				// Entries traversed in original insertion order, so that "first appearance" has a stable meaning
				std::vector<int> source(count);
				std::iota(source.begin(), source.end(), 0);
				std::stable_sort(source.begin(), source.end(), [&](int a, int b)
				    { return mEntries[a].sourceIndex < mEntries[b].sourceIndex; });

				std::unordered_map<std::string, int> rankByKey;
				std::vector<std::string> distinct;
				for (int idx : source)
					if (rankByKey.emplace(mEntries[idx].group, (int)distinct.size()).second)
						distinct.push_back(mEntries[idx].group);

				if (mGroupSortByLabel)
				{
					// Case-insensitive alphabetical (ASCII); on ties, binary order to stay deterministic
					std::sort(distinct.begin(), distinct.end(), [](const std::string& a, const std::string& b)
					    {
				const size_t n = std::min(a.size(), b.size());
				for (size_t i = 0; i < n; i++)
				{
					int ca = std::toupper((unsigned char) a[i]);
					int cb = std::toupper((unsigned char) b[i]);
					if (ca != cb)
						return ca < cb;
				}

				return a.size() != b.size() ? a.size() < b.size() : a < b; });
				}

				// Pinned groups: setGroupsAtStart first, then all the others, then setGroupsAtEnd (each in the order given by the caller).
				// A label present in both lists stays at the start.
				auto endOfStart = std::stable_partition(distinct.begin(), distinct.end(), [&](const std::string& key)
				    { return getGroupAtStartIndex(key) >= 0; });
				std::stable_sort(distinct.begin(), endOfStart, [&](const std::string& a, const std::string& b)
				    { return getGroupAtStartIndex(a) < getGroupAtStartIndex(b); });

				auto firstAtEnd = std::stable_partition(endOfStart, distinct.end(), [&](const std::string& key)
				    { return getGroupAtEndIndex(key) < 0; });
				std::stable_sort(firstAtEnd, distinct.end(), [&](const std::string& a, const std::string& b)
				    { return getGroupAtEndIndex(a) < getGroupAtEndIndex(b); });

				// distinct is now in the final group order
				for (int g = 0; g < (int)distinct.size(); g++)
					rankByKey[distinct[g]] = g;

				for (int i = 0; i < count; i++)
					ranks[i] = rankByKey[mEntries[i].group];
			}

			std::vector<ImageGridSortKey> sortKeys;
			if (hasSort)
			{
				sortKeys.reserve(count);
				for (int i = 0; i < count; i++)
					sortKeys.push_back(makeImageGridSortKey(mEntries[i].value));
			}

			std::vector<int> order(count);
			std::iota(order.begin(), order.end(), 0);
			std::stable_sort(order.begin(), order.end(), [&](int a, int b)
			    {
		if (ranks[a] != ranks[b])
			return ranks[a] < ranks[b];

		if (!sortKeys.empty())
		{
			const ImageGridSortKey& ka = sortKeys[a];
			const ImageGridSortKey& kb = sortKeys[b];

			if (ka.text.empty() != kb.text.empty())
				return !ka.text.empty(); // missing values last, regardless of direction

			int c = compareImageGridSortKeys(ka, kb);
			if (c != 0)
				return mSortDescending ? c > 0 : c < 0;
		}

		return mEntries[a].sourceIndex < mEntries[b].sourceIndex; });

			return order;
		}
	};

	struct Group
	{
		std::string label;
		int firstIndex = 0;
		int count = 0;
		float y = 0;
		int scrollCol = 0;
		float scrollX = 0;
	};

	struct Groups
	{
		std::vector<Group> mGroups;
		std::vector<Vector2i> mCells;
		std::vector<float> mRowTop, mRowReveal;
		std::vector<int> mRowFirst;
		Vector2f mTileSize, mMargin;
		int columns = 1;
		float mGroupHeaderHeight = 0, mGroupSpacing = 0, mTotalHeight = 0, mGroupCamera = 0;
		bool bands = false;
		int mWantedSlot = -1, mWantedSlotCursor = -1;

		void computeLayout(const std::vector<std::string>& keys)
		{
			std::unordered_map<std::string, int> oldScroll;
			if (bands)
				for (const auto& g : mGroups)
					oldScroll[g.label] = g.scrollCol;

			mGroups.clear();
			mCells.clear();
			mRowTop.clear();
			mRowReveal.clear();
			mRowFirst.clear();

			const int dimOpposite = bands ? INT_MAX : Math::max(1, columns);
			const Vector2f tileDistance = mTileSize + mMargin;
			mCells.assign(keys.size(), Vector2i::Zero());

			int col = 0;
			float y = 0;
			bool first = true;
			bool groupStart = false;
			std::string lastKey;
			auto closeRow = [&]()
			{
				if (col != 0)
				{
					col = 0;
					y += tileDistance.y();
				}
			};

			for (int i = 0; i < (int)keys.size(); i++)
			{
				const std::string& key = keys[i];
				if (first || key != lastKey)
				{
					closeRow();
					if (!first)
						y += mGroupSpacing;

					Group group;
					group.label = key;
					group.firstIndex = i;
					group.y = y;
					if (bands)
					{
						auto it = oldScroll.find(key);
						if (it != oldScroll.end())
							group.scrollCol = it->second;
					}
					mGroups.push_back(group);

					y += mGroupHeaderHeight;
					lastKey = key;
					first = false;
					groupStart = true;
				}

				mGroups.back().count++;
				if (col == 0)
				{
					mRowTop.push_back(y);
					mRowReveal.push_back(groupStart ? mGroups.back().y : y);
					mRowFirst.push_back(i);
					groupStart = false;
				}
				mCells[i] = Vector2i(col, (int)mRowTop.size() - 1);
				if (++col == dimOpposite)
					closeRow();
			}
			closeRow();

			mTotalHeight = mRowTop.empty() ? 0.0f : Math::max(0.0f, mRowTop.back() - tileDistance.y());
			if (bands)
			{
				const int visibleCols = Math::max(1, columns);
				for (auto& g : mGroups)
				{
					g.scrollCol = Math::max(0, Math::min(g.scrollCol, Math::max(0, g.count - visibleCols)));
					g.scrollX = g.scrollCol * tileDistance.x();
				}
			}
		}

		float follow(int mCursor, float viewHeight)
		{
			if (mCursor < 0 || mCursor >= (int)mCells.size())
				return mGroupCamera;

			const int row = mCells[mCursor].y();
			const float top = mRowReveal[row];
			const float bottom = mRowTop[row] + mTileSize.y();
			float camera = mGroupCamera;
			if (top < camera)
				camera = top;
			else if (bottom > camera + viewHeight)
				camera = bottom - viewHeight;

			mGroupCamera = Math::max(0.0f, camera);
			return mGroupCamera;
		}

		int remapBandMove(int from, int axis, int step)
		{
			if (from < 0 || from >= (int)mCells.size() || mGroups.empty())
				return from;

			const Vector2i cell = mCells[from];
			const Group& current = mGroups[cell.y()];
			if (axis == 1)
				return Math::max(current.firstIndex, Math::min(from + step, current.firstIndex + current.count - 1));

			const int visibleCols = Math::max(1, columns);
			int slot = (mWantedSlotCursor == from && mWantedSlot >= 0) ? mWantedSlot : cell.x() - current.scrollCol;
			slot = Math::max(0, Math::min(slot, visibleCols - 1));
			const int band = Math::max(0, Math::min(cell.y() + step, (int)mGroups.size() - 1));
			if (band == cell.y())
				return from;

			const Group& target = mGroups[band];
			const int col = Math::max(0, Math::min(target.scrollCol + slot, target.count - 1));
			mWantedSlot = slot;
			mWantedSlotCursor = target.firstIndex + col;
			return mWantedSlotCursor;
		}

		// Returns the band to move, or -1
		int scrollBandToCursor(int mCursor, float& targetX)
		{
			if (!bands || mCursor < 0 || mCursor >= (int)mCells.size() || mGroups.empty())
				return -1;

			const int band = mCells[mCursor].y();
			const int col = mCells[mCursor].x();
			Group& group = mGroups[band];
			const int visibleCols = Math::max(1, columns);
			int target = group.scrollCol;
			if (col < target)
				target = col;
			else if (col >= target + visibleCols)
				target = col - visibleCols + 1;

			target = Math::max(0, Math::min(target, Math::max(0, group.count - visibleCols)));
			group.scrollCol = target;
			targetX = target * (mTileSize.x() + mMargin.x());
			return group.scrollX == targetX ? -1 : band;
		}

		void stopOthers(int band)
		{
			for (int b = 0; b < (int)mGroups.size(); b++)
				if (b != band)
					mGroups[b].scrollX = mGroups[b].scrollCol * (mTileSize.x() + mMargin.x());
		}

		int bandAt(float worldY) const
		{
			if (mGroups.empty())
				return -1;

			int band = 0;
			for (int b = 0; b < (int)mGroups.size(); b++)
			{
				if (mGroups[b].y > worldY)
					break;
				band = b;
			}
			return band;
		}

		void dragBand(int mDragBand, int dx)
		{
			if (mDragBand < 0 || mDragBand >= (int)mGroups.size())
				return;

			Group& group = mGroups[mDragBand];
			const float distance = mTileSize.x() + mMargin.x();
			const float maxX = Math::max(0, group.count - Math::max(1, columns)) * distance;
			group.scrollX = Math::max(0.0f, Math::min(group.scrollX + dx, maxX));
		}

		bool endBandDrag(int mDragBand, float& targetX, int& mCursor)
		{
			if (mDragBand < 0 || mDragBand >= (int)mGroups.size())
				return false;

			Group& group = mGroups[mDragBand];
			const float distance = mTileSize.x() + mMargin.x();
			const int visibleCols = Math::max(1, columns);
			const int maxScroll = Math::max(0, group.count - visibleCols);
			int col = static_cast<int>(std::lround(group.scrollX / distance));
			col = Math::max(0, Math::min(col, maxScroll));
			group.scrollCol = col;
			targetX = col * distance;

			if (mCursor >= 0 && mCursor < (int)mCells.size() && mCells[mCursor].y() == mDragBand)
			{
				const int cursorCol = mCells[mCursor].x();
				mCursor = group.firstIndex + Math::max(col, Math::min(cursorCol, Math::min(col + visibleCols - 1, group.count - 1)));
			}
			return true;
		}

		bool isInBandWindow(int i, float viewWidth) const
		{
			if (!bands || i < 0 || i >= (int)mCells.size() || mCells[i].y() >= (int)mGroups.size())
				return true;

			const float distance = mTileSize.x() + mMargin.x();
			const Group& group = mGroups[mCells[i].y()];
			const float x = mCells[i].x() * distance;
			return x + mTileSize.x() >= group.scrollX - EXTRAITEMS * distance && x <= group.scrollX + viewWidth + EXTRAITEMS * distance;
		}

		float getBandScrollX(float rowTop) const
		{
			if (mGroups.empty() || mRowTop.empty())
				return 0;

			const float half = (mTileSize.y() + mMargin.y()) / 2;
			int band = (int)(std::upper_bound(mRowTop.begin(), mRowTop.end(), rowTop + half) - mRowTop.begin()) - 1;
			band = Math::max(0, Math::min(band, (int)mGroups.size() - 1));
			return mGroups[band].scrollX;
		}

		int moveByRows(int mCursor, int rows)
		{
			if (bands)
				return remapBandMove(mCursor, 2, rows);

			if (mCursor < 0 || mCursor >= (int)mCells.size() || mRowTop.empty())
				return mCursor;

			const Vector2i cell = mCells[mCursor];
			const int row = Math::max(0, Math::min(cell.y() + rows, (int)mRowTop.size() - 1));
			const int first = mRowFirst[row];
			const int last = (row + 1 < (int)mRowFirst.size() ? mRowFirst[row + 1] : (int)mCells.size()) - 1;
			return Math::min(first + cell.x(), last);
		}

		Vector2i getVisibleRange(float mCameraOffset, float height) const
		{
			if (mRowTop.empty())
				return Vector2i(0, -1);

			const Vector2f tileDistance = mTileSize + mMargin;
			const float top = mCameraOffset - EXTRAITEMS * tileDistance.y() - mTileSize.y();
			const float bottom = mCameraOffset + height + EXTRAITEMS * tileDistance.y();
			const int r0 = (int)(std::lower_bound(mRowTop.begin(), mRowTop.end(), top) - mRowTop.begin());
			const int r1 = (int)(std::upper_bound(mRowTop.begin(), mRowTop.end(), bottom) - mRowTop.begin());
			const int start = r0 < (int)mRowFirst.size() ? mRowFirst[r0] : (int)mCells.size();
			const int end = r1 < (int)mRowFirst.size() ? mRowFirst[r1] - 1 : (int)mCells.size() - 1;
			return Vector2i(start, end);
		}
	};
}   // namespace OldGridGroups

#endif   // ES_RUST_TESTS_REFERENCE_OLD_GRID_GROUPS_H
