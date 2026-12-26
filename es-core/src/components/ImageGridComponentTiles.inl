// ImageGridComponent template implementation — tiles.

// The tile of a place, that is out of the grid when its end is followed by its start
template <typename T>
std::shared_ptr<GridTileComponent> ImageGridComponent<T>::createTile(int place)
{
	auto tile = std::make_shared<GridTileComponent>(mWindow);

	float middle[2];
	es_grid_place(rustGrid(), place, middle);

	tile->setOrigin(0.5f, 0.5f);
	tile->setPosition(middle[0], middle[1]);
	tile->setSize(getTileSize());

	if (mTheme)
		tile->applyTheme(mTheme, mName, "gridtile", ThemeFlags::ALL);

	if (mOptions->layout[0] != 0 && mOptions->layout[1] != 0)
		tile->forceSize(getTileSize(), mAutoLayoutZoom);

	return tile;
}

template <typename T>
void ImageGridComponent<T>::preloadTiles()
{
	if (mLayoutDirty)
		computeLayout();

	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		typename IList<ImageGridData, T>::Entry& entry = mEntries[i];
		if (entry.data.tile != nullptr)
			continue;

		auto tile = createTile(i);
		tile->setVisible(false);

		loadTile(tile, entry);

		entry.data.tile = tile;
	}
}

template <typename T>
void ImageGridComponent<T>::ensureVisibleTileExist()
{
	if (mEntries.size() == 0)
		return;

	if (mLayoutDirty)
		computeLayout();

	std::vector<EsGridNeeded> tiles;
	es_grid_prepare(rustGrid(), &tiles, [](void* out, const EsGridNeeded* tile)
	    { static_cast<std::vector<EsGridNeeded>*>(out)->push_back(*tile); });

	mScrollLoopTiles.clear();

	for (const EsGridNeeded& needed : tiles)
	{
		auto& entry = mEntries[needed.item];
		if (needed.need == ES_GRID_HIDDEN)
		{
			hideTile(entry);
			continue;
		}

		showTile(needed.item);

		if (needed.need == ES_GRID_TWICE)
		{
			auto tile = createTile(needed.place);
			loadTile(tile, entry);
			mScrollLoopTiles[needed.place] = tile;
		}
	}
}

template <typename T>
void ImageGridComponent<T>::showTile(int index)
{
	auto& entry = mEntries[index];
	if (entry.data.tile != nullptr && entry.data.tile->isVisible())
		return;

	if (entry.data.tile != nullptr)
	{
		loadTile(entry.data.tile, entry);
		entry.data.tile->setVisible(true);
		mVisibleTiles.push_back(entry.data.tile);
	}
	else
	{
		auto tile = createTile(index);
		loadTile(tile, entry);

		entry.data.tile = tile;

		if (tile->isVisible())
			mVisibleTiles.push_back(tile);

		if (mCursor == index)
		{
			unselectTiles(false);
			mLastCursor = mCursor;
			tile->setSelected(true, true, nullptr, true);
		}
	}

	if (mShowing)
		entry.data.tile->onShow();
}

template <typename T>
void ImageGridComponent<T>::hideTile(typename IList<ImageGridData, T>::Entry& entry)
{
	auto& tile = entry.data.tile;
	if (tile == nullptr)
		return;

	if (tile->isVisible())
		tile->setVisible(false);

	auto it = std::find(mVisibleTiles.cbegin(), mVisibleTiles.cend(), tile);
	if (it != mVisibleTiles.cend())
		mVisibleTiles.erase(it);

	if (!mShowing)
	{
		tile->resetImages();
		tile = nullptr;
	}
	else if (tile->isShowing())
		tile->onHide();
}

template <typename T>
ImageGridComponent<T>::ImageGridComponent(Window* window) : IList<ImageGridData, T>(window), mOptions(es_grid_init(state())), mScrollbar(window)
{
	Vector2f screen = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	mLayoutDirty = true;
	mGroupSortByLabel = true;
	mSortDescending = false;
	mEntriesReordered = false;
	mNextSourceIndex = 0;

	mGridSizeOverride = Vector2f::Zero();
	mAutoLayoutZoom = 1.0;

	mVideoDelay = 750;
	mAllowVideo = false;
	mName = "grid";
	mEntriesDirty = true;

	mLastCursor = -1;
	mLastCursorState = CursorState::CURSOR_STOPPED;

	mDefaultGameTexture = ":/cartridge.svg";
	mDefaultFolderTexture = ":/folder.svg";
	mDefaultLogoBackgroundTexture = "";

	mAnimateSelection = true;
	mSize = screen * 0.80f;

	const Vector2f margin = screen * 0.07f;
	const Vector2f tileSize = GridTileComponent::getDefaultTileSize();
	std::copy_n(&margin.x(), 2, mOptions->margin);
	std::copy_n(&tileSize.x(), 2, mOptions->tile);

	mImageSource = THUMBNAIL;

	mCursorChangedCallback = nullptr;
}
