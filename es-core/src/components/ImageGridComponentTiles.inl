// ImageGridComponent template implementation — tiles.

template <typename T>
std::shared_ptr<GridTileComponent> ImageGridComponent<T>::createTile(int i, int dimOpposite, Vector2f tileDistance, Vector2f startPosition)
{
	// Create tiles
	auto tile = std::make_shared<GridTileComponent>(mWindow);

	int X = i % (int)dimOpposite;
	int Y = i / (int)dimOpposite;

	if (i < 0)
	{
		X = (i + mEntries.size() - 1) % (int)dimOpposite;
		Y = ((i + mEntries.size() - 1) / (int)dimOpposite) - ((mEntries.size() - 1) / (int)dimOpposite);
	}

	if (!isVertical())
		std::swap(X, Y);

	tile->setOrigin(0.5f, 0.5f);
	if (hasGroups() && i >= 0 && i < (int)mCells.size())
		tile->setPosition(mCells[i].x() * tileDistance.x() + startPosition.x(), mRowTop[mCells[i].y()] + startPosition.y());
	else
		tile->setPosition(X * tileDistance.x() + startPosition.x(), Y * tileDistance.y() + startPosition.y());
	tile->setSize(mTileSize);

	if (mTheme)
		tile->applyTheme(mTheme, mName, "gridtile", ThemeFlags::ALL);

	if (mAutoLayout.x() != 0 && mAutoLayout.y() != 0)
		tile->forceSize(mTileSize, mAutoLayoutZoom);

	return tile;
}

template <typename T>
void ImageGridComponent<T>::preloadTiles()
{
	if (mLayoutDirty)
		computeLayout();

	int dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());

	Vector2f startPosition = mTileSize / 2;
	startPosition += Vector2f(mPadding.x(), mPadding.y());

	Vector2f tileDistance = mTileSize + mMargin;

	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		typename IList<ImageGridData, T>::Entry& entry = mEntries[i];
		if (entry.data.tile != nullptr)
			continue;

		auto tile = createTile(i, dimOpposite, tileDistance, startPosition);
		tile->setVisible(false);

		loadTile(tile, entry);

		entry.data.tile = tile;
	}
}

template <typename T>
void ImageGridComponent<T>::ensureVisibleTileExist()
{
	if (mEntries.size() == 0 || mGridDimension.y() == 0 || mGridDimension.x() == 0)
		return;

	int dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());

	Vector2f tileDistance = mTileSize + mMargin;

	if (mLayoutDirty)
		computeLayout();

	auto range = getVisibleRange();
	int startIndex = range.x();   // position - EXTRAITEMS * dimOpposite;
	int endIndex = range.y();     // startIndex + dimExt * dimOpposite;

	if (startIndex < 0)
		startIndex = 0;

	if (endIndex > (int)mEntries.size() - 1)
		endIndex = mEntries.size() - 1;

	if (!hasGroups())   // with groups, mTotalHeight is computed by computeLayout()
	{
		int totalCols = Math::max(0, mEntries.size() - 1) / dimOpposite;
		mTotalHeight = Math::max(0.0f, (float)(isVertical() ? tileDistance.y() : tileDistance.x()) * (totalCols - 1));
	}

	Vector2f startPosition = mTileSize / 2;
	startPosition += Vector2f(mPadding.x(), mPadding.y());

	mScrollLoopTiles.clear();

	// Outside the scroll loop, tiles only exist for the visible window. Scan the union of
	// the previous and current windows instead of every game in the system.
	int scanStart = 0;
	int scanEnd = (int)mEntries.size() - 1;
	if (!mScrollLoop)
	{
		if (mLastVisibleStart >= 0)
		{
			scanStart = Math::min(startIndex, mLastVisibleStart);
			scanEnd = Math::max(endIndex, mLastVisibleEnd);
		}

		scanStart = Math::max(0, Math::min(scanStart, (int)mEntries.size() - 1));
		scanEnd = Math::max(0, Math::min(scanEnd, (int)mEntries.size() - 1));

		mLastVisibleStart = startIndex;
		mLastVisibleEnd = endIndex;
	}
	else
	{
		mLastVisibleStart = -1;
		mLastVisibleEnd = -1;
	}

	int from = mScrollLoop ? Math::min(range.x(), 0) : scanStart;
	int to = mScrollLoop ? Math::max(range.y(), mEntries.size()) : scanEnd + 1;

	for (int idx = from; idx < to; idx++)
	{
		int i = idx;

		if (mScrollLoop)
		{
			int min = dimOpposite == 1 ? 0 : (mEntries.size() % dimOpposite) - dimOpposite;
			int max = mEntries.size() - min;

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

			if (i < 0 || i >= (int)mEntries.size())
				continue;
		}

		typename IList<ImageGridData, T>::Entry& entry = mEntries[i];

		if ((mScrollLoop && idx >= range.x() && idx <= range.y()) || (!mScrollLoop && i >= startIndex && i <= endIndex && isInBandWindow(i)))
		{
			if (entry.data.tile == nullptr)
			{
				// Create tiles
				auto tile = createTile(i, dimOpposite, tileDistance, startPosition);
				loadTile(tile, entry);

				entry.data.tile = tile;

				if (tile->isVisible())
					mVisibleTiles.push_back(tile);

				if (mCursor == i)
				{
					auto curTile = getSelectedTile();
					while (curTile != nullptr)
					{
						curTile->setSelected(false, false, nullptr, true);
						curTile = getSelectedTile();
					}

					mLastCursor = mCursor;
					tile->setSelected(true, true, nullptr, true);
				}

				if (mShowing)
					tile->onShow();
			}
			else if (!entry.data.tile->isVisible())
			{
				loadTile(entry.data.tile, entry);
				entry.data.tile->setVisible(true);

				mVisibleTiles.push_back(entry.data.tile);

				if (mShowing)
					entry.data.tile->onShow();
			}

			if ((mScrollLoop && i < startIndex) || i > endIndex)
			{
				auto tile = createTile(idx, dimOpposite, tileDistance, startPosition);
				loadTile(tile, entry);
				mScrollLoopTiles[idx] = tile;
			}
		}
		else if (entry.data.tile != nullptr)
		{
			if (entry.data.tile->isVisible())
				entry.data.tile->setVisible(false);

			auto it = std::find(mVisibleTiles.cbegin(), mVisibleTiles.cend(), entry.data.tile);
			if (it != mVisibleTiles.cend())
				mVisibleTiles.erase(it);

			if (!mShowing)
			{
				entry.data.tile->resetImages();
				entry.data.tile = nullptr;
			}
			else if (entry.data.tile->isShowing())
				entry.data.tile->onHide();
		}
	}
}

template <typename T>
ImageGridComponent<T>::ImageGridComponent(Window* window) : IList<ImageGridData, T>(window), mScrollbar(window)
{
	Vector2f screen = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	mCameraOffset = 0;
	mTotalHeight = 0;

	mGroupHeaderHeight = 0;
	mGroupSpacing = 0;
	mGroupCamera = 0;
	mLayoutDirty = true;
	mGroupSortByLabel = true;
	mSortDescending = false;
	mEntriesReordered = false;
	mNextSourceIndex = 0;
	mGroupBands = false;
	mBandAxis = 0;
	mBandStep = 1;
	mWantedSlot = -1;
	mWantedSlotCursor = -1;
	mDragAxis = 0;
	mDragBand = -1;
	mScreenY = 0;
	mScreenScaleY = 1;

	mPressedCursor = -1;
	mPressedPoint = Vector2i(-1, -1);
	mIsDragging = false;
	mTimeHoldingButton = -1;

	mGridSizeOverride = Vector2f::Zero();
	mAutoLayout = Vector2f::Zero();
	mAutoLayoutZoom = 1.0;

	mVideoDelay = 750;
	mAllowVideo = false;
	mName = "grid";
	mStartPosition = 0;
	mEntriesDirty = true;

	mLastCursor = -1;
	mLastCursorState = CursorState::CURSOR_STOPPED;

	mDefaultGameTexture = ":/cartridge.svg";
	mDefaultFolderTexture = ":/folder.svg";
	mDefaultLogoBackgroundTexture = "";

	mAnimateSelection = true;
	mSize = screen * 0.80f;
	mMargin = screen * 0.07f;
	mPadding = Vector4f::Zero();
	mTileSize = GridTileComponent::getDefaultTileSize();

	mImageSource = THUMBNAIL;

	mCenterSelection = CenterSelection::NEVER;
	mScrollLoop = false;
	mScrollDirection = SCROLL_VERTICALLY;

	mCursorChangedCallback = nullptr;
}
