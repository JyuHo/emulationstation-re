// ImageGridComponent template implementation — layout.

template <typename T>
void ImageGridComponent<T>::computeLayout()
{
	mLayoutDirty = false;

	mHeaders.clear();

	if (!hasGroups())
	{
		es_groups_clear(mGroups.get());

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
		es_groups_set_camera(mGroups.get(), 0);
		mCameraOffset = 0;
	}

	const auto labels = Utils::RustText::views(keys);
	const EsGrid grid = getGrid();
	const EsGroupStyle style = { mGroupHeaderHeight, mGroupSpacing, hasBands() };
	mHeaders.resize(es_groups_arrange(mGroups.get(), { labels.data(), labels.size() }, &grid, &style));
	mTotalHeight = es_groups_length(mGroups.get());

	scrollBandToCursor(false);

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

	return es_groups_follow(mGroups.get(), mCursor, mSize.y() - mPadding.y() - mPadding.w());
}

// Vertical movement in rows: same column, or last tile if the target row is partial
// Band mode: movement starting from entry "from". axis 1 = horizontal (bounded to the band),
// axis 2 = vertical (step bands, keeping the same visual column)
template <typename T>
int ImageGridComponent<T>::remapBandMove(int from, int axis, int step)
{
	return axis == 1 ? es_groups_in_band(mGroups.get(), from, step) : es_groups_by_rows(mGroups.get(), from, step);
}

// Band mode: keeps the selected tile within the horizontal window of its band
template <typename T>
void ImageGridComponent<T>::scrollBandToCursor(bool animate)
{
	int32_t band;
	float to;
	if (es_groups_show(mGroups.get(), mCursor, &band, &to))
		animateBandTo(band, to, animate);
}

// Brings the band to its target offset (animated or not)
template <typename T>
void ImageGridComponent<T>::animateBandTo(int band, float targetX, bool animate)
{
	// Only one band animates at a time: the others are snapped to their target
	es_groups_stop_others(mGroups.get(), band);

	EsText label;
	const float fromX = es_groups_get(mGroups.get(), band, &label).scroll;
	if (!animate || fromX == targetX)
	{
		es_groups_scroll_to(mGroups.get(), band, targetX);
		mEntriesDirty = true;
		return;
	}

	auto func = [this, band, fromX, targetX](float t)
	{
		es_groups_scroll_to(mGroups.get(), band, es_grid_slide(fromX, targetX, t));
		mEntriesDirty = true;
	};

	((GuiComponent*)this)->setAnimation(new LambdaAnimation(func, 200), 0, [this, band, targetX]
	    {
		es_groups_scroll_to(mGroups.get(), band, targetX);
		mEntriesDirty = true; }, false, 3);
}

// Band located under a screen y coordinate (mouse)
template <typename T>
int ImageGridComponent<T>::getBandAtScreenY(int y)
{
	const float localY = (y - mScreenY) / (mScreenScaleY > 0 ? mScreenScaleY : 1.0f);
	return es_groups_band_at(mGroups.get(), localY + mCameraOffset - mPadding.y());
}

// Horizontal drag: the band follows the finger / mouse, bounded at its ends
template <typename T>
void ImageGridComponent<T>::dragBand(int dx)
{
	es_groups_drag(mGroups.get(), mDragBand, dx);
	mEntriesDirty = true;
}

// End of horizontal drag: snaps the band to the nearest column, and brings the selection back into the window
template <typename T>
void ImageGridComponent<T>::endBandDrag()
{
	float to;
	int32_t cursor = mCursor;
	if (!es_groups_drop(mGroups.get(), mDragBand, &to, &cursor))
		return;

	animateBandTo(mDragBand, to, ALLOWANIMATIONS);

	if (cursor != mCursor)
	{
		mCursor = cursor;
		onCursorChanged(CURSOR_STOPPED);
	}
}

// Band mode: is the tile within the horizontal window (+ margin) of its band? If not, no need to create it
template <typename T>
bool ImageGridComponent<T>::isInBandWindow(int i)
{
	return !hasBands() || es_groups_is_near(mGroups.get(), i, mSize.x());
}

// Band mode: horizontal offset of the band containing this tile (found by its vertical position)
template <typename T>
float ImageGridComponent<T>::getBandScrollX(const std::shared_ptr<GridTileComponent>& tile)
{
	return es_groups_scroll_at(mGroups.get(), tile->getPosition().y() - mTileSize.y() / 2 - mPadding.y());
}

template <typename T>
int ImageGridComponent<T>::moveByRows(int rows)
{
	if (mLayoutDirty)
		computeLayout();

	return es_groups_by_rows(mGroups.get(), mCursor, rows);
}

template <typename T>
Vector2i ImageGridComponent<T>::getVisibleRange()
{
	int32_t range[2];
	if (hasGroups())
	{
		if (mLayoutDirty)
			computeLayout();

		es_groups_range(mGroups.get(), mCameraOffset, mSize.y(), range);
		return Vector2i(range[0], range[1]);
	}

	const EsGrid grid = getGrid();
	es_grid_range(&grid, mCameraOffset, range);
	return Vector2i(range[0], range[1]);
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
