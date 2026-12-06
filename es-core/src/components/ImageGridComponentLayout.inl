// ImageGridComponent template implementation — layout.

template <typename T>
void ImageGridComponent<T>::computeLayout()
{
	mLayoutDirty = false;

	// Band mode: keep each band's horizontal scroll across a recomputation
	std::unordered_map<std::string, int> oldScroll;
	if (hasBands())
		for (const auto& g : mGroups)
			oldScroll[g.label] = g.scrollCol;

	mGroups.clear();
	mCells.clear();
	mRowTop.clear();
	mRowReveal.clear();
	mRowFirst.clear();

	if (!hasGroups())
	{
		std::vector<std::string> noKeys;
		const bool changed = mSortBy.empty() ? restoreEntryOrder() : arrangeEntries(noKeys, false);

		if (changed)
		{
			// Without groups the camera relies on mStartPosition: restart from the beginning and realign on the cursor
			mStartPosition = 0;
			mCameraOffset = 0;
			onCursorChanged(CURSOR_STOPPED);
		}

		return;
	}

	// Group keys, then physical grouping of entries with the same key
	std::vector<std::string> keys(mEntries.size());
	for (int i = 0; i < (int)mEntries.size(); i++)
		keys[i] = getGroupKey(mEntries[i]);

	const bool reordered = arrangeEntries(keys, true);
	if (reordered)
	{
		mGroupCamera = 0;
		mCameraOffset = 0;
	}

	const bool bands = hasBands();
	const int dimOpposite = bands ? INT_MAX : Math::max(1, mGridDimension.x());   // in bands mode, a single row per group
	const Vector2f tileDistance = mTileSize + mMargin;

	mCells.assign(mEntries.size(), Vector2i::Zero());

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

	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		const std::string& key = keys[i];
		if (first || key != lastKey)
		{
			closeRow();   // finishes the last (partial) row of the previous group

			if (!first)
				y += mGroupSpacing;

			ImageGridGroup group;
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

	// Same semantics as the historical calculation: top of the second-to-last row
	mTotalHeight = mRowTop.empty() ? 0.0f : Math::max(0.0f, mRowTop.back() - tileDistance.y());

	if (bands)
	{
		const int visibleCols = Math::max(1, mGridDimension.x());
		for (auto& g : mGroups)
		{
			g.scrollCol = Math::max(0, Math::min(g.scrollCol, Math::max(0, g.count - visibleCols)));
			g.scrollX = g.scrollCol * tileDistance.x();
		}

		scrollBandToCursor(false);
	}

	// The cursor may have changed row: realign the camera (mLayoutDirty is already false, no recursion)
	if (reordered)
		mCameraOffset = getGroupedCameraOffset();
}

// Target camera (NEVER mode): keeps the selected tile fully visible,
// and the group header when on its first row
template <typename T>
float ImageGridComponent<T>::getGroupedCameraOffset()
{
	if (mLayoutDirty)
		computeLayout();

	if (mCursor < 0 || mCursor >= (int)mCells.size())
		return mGroupCamera;

	const int row = mCells[mCursor].y();
	const float viewHeight = mSize.y() - mPadding.y() - mPadding.w();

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

// Vertical movement in rows: same column, or last tile if the target row is partial
// Band mode: movement starting from entry "from". axis 1 = horizontal (bounded to the band),
// axis 2 = vertical (step bands, keeping the same visual column)
template <typename T>
int ImageGridComponent<T>::remapBandMove(int from, int axis, int step)
{
	if (from < 0 || from >= (int)mCells.size() || mGroups.empty())
		return from;

	const Vector2i cell = mCells[from];
	const ImageGridGroup& current = mGroups[cell.y()];

	if (axis == 1)
		return Math::max(current.firstIndex, Math::min(from + step, current.firstIndex + current.count - 1));

	const int visibleCols = Math::max(1, mGridDimension.x());

	int slot = (mWantedSlotCursor == from && mWantedSlot >= 0) ? mWantedSlot : cell.x() - current.scrollCol;
	slot = Math::max(0, Math::min(slot, visibleCols - 1));

	const int band = Math::max(0, Math::min(cell.y() + step, (int)mGroups.size() - 1));
	if (band == cell.y())
		return from;

	const ImageGridGroup& target = mGroups[band];
	const int col = Math::max(0, Math::min(target.scrollCol + slot, target.count - 1));

	mWantedSlot = slot;
	mWantedSlotCursor = target.firstIndex + col;

	return mWantedSlotCursor;
}

// Band mode: keeps the selected tile within the horizontal window of its band
template <typename T>
void ImageGridComponent<T>::scrollBandToCursor(bool animate)
{
	if (!hasBands() || mCursor < 0 || mCursor >= (int)mCells.size() || mGroups.empty())
		return;

	const int band = mCells[mCursor].y();
	const int col = mCells[mCursor].x();
	ImageGridGroup& group = mGroups[band];

	const int visibleCols = Math::max(1, mGridDimension.x());
	const float distance = mTileSize.x() + mMargin.x();

	int target = group.scrollCol;
	if (col < target)
		target = col;
	else if (col >= target + visibleCols)
		target = col - visibleCols + 1;

	target = Math::max(0, Math::min(target, Math::max(0, group.count - visibleCols)));
	group.scrollCol = target;

	const float targetX = target * distance;
	if (group.scrollX == targetX)
		return;

	animateBandTo(band, targetX, animate);
}

// Brings the band to its target offset (animated or not)
template <typename T>
void ImageGridComponent<T>::animateBandTo(int band, float targetX, bool animate)
{
	if (band < 0 || band >= (int)mGroups.size())
		return;

	ImageGridGroup& group = mGroups[band];
	const float distance = mTileSize.x() + mMargin.x();

	// Only one band animates at a time: the others are snapped to their target
	for (int b = 0; b < (int)mGroups.size(); b++)
		if (b != band)
			mGroups[b].scrollX = mGroups[b].scrollCol * distance;

	if (!animate || group.scrollX == targetX)
	{
		group.scrollX = targetX;
		mEntriesDirty = true;
		return;
	}

	const float fromX = group.scrollX;

	auto func = [this, band, fromX, targetX](float t)
	{
		if (band >= (int)mGroups.size())
			return;

		t -= 1;   // cubic ease out
		float pct = Math::lerp(0, 1, t * t * t + 1);

		mGroups[band].scrollX = targetX * pct + fromX * (1.0 - pct);
		mEntriesDirty = true;
	};

	((GuiComponent*)this)->setAnimation(new LambdaAnimation(func, 200), 0, [this, band, targetX]
	    {
		if (band < (int)mGroups.size())
			mGroups[band].scrollX = targetX;

		mEntriesDirty = true; }, false, 3);
}

// Band located under a screen y coordinate (mouse)
template <typename T>
int ImageGridComponent<T>::getBandAtScreenY(int y)
{
	if (mGroups.empty())
		return -1;

	const float localY = (y - mScreenY) / (mScreenScaleY > 0 ? mScreenScaleY : 1.0f);
	const float worldY = localY + mCameraOffset - mPadding.y();   // same reference frame as group.y

	int band = 0;
	for (int b = 0; b < (int)mGroups.size(); b++)
	{
		if (mGroups[b].y > worldY)
			break;

		band = b;
	}

	return band;
}

// Horizontal drag: the band follows the finger / mouse, bounded at its ends
template <typename T>
void ImageGridComponent<T>::dragBand(int dx)
{
	if (mDragBand < 0 || mDragBand >= (int)mGroups.size())
		return;

	ImageGridGroup& group = mGroups[mDragBand];

	const float distance = mTileSize.x() + mMargin.x();
	const int visibleCols = Math::max(1, mGridDimension.x());
	const float maxX = Math::max(0, group.count - visibleCols) * distance;

	group.scrollX = Math::max(0.0f, Math::min(group.scrollX + dx, maxX));
	mEntriesDirty = true;
}

// End of horizontal drag: snaps the band to the nearest column, and brings the selection back into the window
template <typename T>
void ImageGridComponent<T>::endBandDrag()
{
	if (mDragBand < 0 || mDragBand >= (int)mGroups.size())
		return;

	ImageGridGroup& group = mGroups[mDragBand];

	const float distance = mTileSize.x() + mMargin.x();
	const int visibleCols = Math::max(1, mGridDimension.x());
	const int maxScroll = Math::max(0, group.count - visibleCols);

	int col = static_cast<int>(std::lround(group.scrollX / distance));
	col = Math::max(0, Math::min(col, maxScroll));

	group.scrollCol = col;
	animateBandTo(mDragBand, col * distance, ALLOWANIMATIONS);

	if (mCursor >= 0 && mCursor < (int)mCells.size() && mCells[mCursor].y() == mDragBand)
	{
		const int cursorCol = mCells[mCursor].x();
		const int clamped = Math::max(col, Math::min(cursorCol, Math::min(col + visibleCols - 1, group.count - 1)));

		if (clamped != cursorCol)
		{
			mCursor = group.firstIndex + clamped;
			onCursorChanged(CURSOR_STOPPED);
		}
	}
}

// Band mode: is the tile within the horizontal window (+ margin) of its band? If not, no need to create it
template <typename T>
bool ImageGridComponent<T>::isInBandWindow(int i)
{
	if (!hasBands() || i < 0 || i >= (int)mCells.size() || mCells[i].y() >= (int)mGroups.size())
		return true;

	const float distance = mTileSize.x() + mMargin.x();
	const ImageGridGroup& group = mGroups[mCells[i].y()];

	const float x = mCells[i].x() * distance;
	const float viewWidth = mSize.x();

	return x + mTileSize.x() >= group.scrollX - EXTRAITEMS * distance && x <= group.scrollX + viewWidth + EXTRAITEMS * distance;
}

// Band mode: horizontal offset of the band containing this tile (found by its vertical position)
template <typename T>
float ImageGridComponent<T>::getBandScrollX(const std::shared_ptr<GridTileComponent>& tile)
{
	if (mGroups.empty() || mRowTop.empty())
		return 0;

	const float rowTop = tile->getPosition().y() - mTileSize.y() / 2 - mPadding.y();
	const float half = (mTileSize.y() + mMargin.y()) / 2;

	int band = (int)(std::upper_bound(mRowTop.begin(), mRowTop.end(), rowTop + half) - mRowTop.begin()) - 1;
	band = Math::max(0, Math::min(band, (int)mGroups.size() - 1));

	return mGroups[band].scrollX;
}

template <typename T>
int ImageGridComponent<T>::moveByRows(int rows)
{
	if (mLayoutDirty)
		computeLayout();

	if (hasBands())
		return remapBandMove(mCursor, 2, rows);

	if (mCursor < 0 || mCursor >= (int)mCells.size() || mRowTop.empty())
		return mCursor;

	const Vector2i cell = mCells[mCursor];
	const int row = Math::max(0, Math::min(cell.y() + rows, (int)mRowTop.size() - 1));

	const int first = mRowFirst[row];
	const int last = (row + 1 < (int)mRowFirst.size() ? mRowFirst[row + 1] : (int)mEntries.size()) - 1;

	return Math::min(first + cell.x(), last);
}

template <typename T>
Vector2i ImageGridComponent<T>::getVisibleRange()
{
	if (hasGroups())
	{
		if (mLayoutDirty)
			computeLayout();

		if (mRowTop.empty())
			return Vector2i(0, -1);

		const Vector2f tileDistance = mTileSize + mMargin;

		const float top = mCameraOffset - EXTRAITEMS * tileDistance.y() - mTileSize.y();
		const float bottom = mCameraOffset + mSize.y() + EXTRAITEMS * tileDistance.y();

		const int r0 = (int)(std::lower_bound(mRowTop.begin(), mRowTop.end(), top) - mRowTop.begin());
		const int r1 = (int)(std::upper_bound(mRowTop.begin(), mRowTop.end(), bottom) - mRowTop.begin());

		const int start = r0 < (int)mRowFirst.size() ? mRowFirst[r0] : (int)mEntries.size();
		const int end = r1 < (int)mRowFirst.size() ? mRowFirst[r1] - 1 : (int)mEntries.size() - 1;

		return Vector2i(start, end);
	}

	int dimExt = isVertical() ? mGridDimension.y() : mGridDimension.x();
	int dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());

	Vector2f tileDistance = mTileSize + mMargin;

	int position = mCameraOffset / (isVertical() ? tileDistance.y() : tileDistance.x()) * dimOpposite;

	int startIndex = position - EXTRAITEMS * dimOpposite;
	int endIndex = startIndex + dimExt * dimOpposite;

	return Vector2i(startIndex, endIndex);
}

template <typename T>
void ImageGridComponent<T>::onSizeChanged()
{
	IList<ImageGridData, T>::onSizeChanged();

	if (mTheme == nullptr || mSize.x() <= 0 || mSize.y() <= 0)
		return;

	calcGridDimension();
	mEntriesDirty = true;
	mLayoutDirty = true;
}
