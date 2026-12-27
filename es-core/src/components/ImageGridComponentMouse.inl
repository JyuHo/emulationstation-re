// ImageGridComponent template implementation — mouse.

template <typename T>
bool ImageGridComponent<T>::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	auto ret = GuiComponent::hitTest(x, y, parentTransform, pResult);

	const Transform4x4f trans = parentTransform * GuiComponent::getTransform();

	for (const auto& tile : mVisibleTiles)
	{
		Transform4x4f tileTrans = getTileTransform(trans, tile);
		tile->hitTest(x, y, tileTrans, pResult);
	}

	return ret;
}

template <typename T>
bool ImageGridComponent<T>::onMouseWheel(int delta)
{
	if (mLayoutDirty && es_grid_has_groups(state()))
		computeLayout();

	const int item = es_grid_wheel(rustGrid(), -delta);
	if (item >= 0)
	{
		mCursor = item;
		onCursorChanged(CURSOR_STOPPED);
	}

	return true;
}

template <typename T>
bool ImageGridComponent<T>::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button != 1)
		return false;

	if (pressed)
		onMousePressed(x, y);
	else
	{
		const EsGridReleased released = es_grid_release(rustGrid());
		if (mWindow->hasMouseCapture(this))
			onMouseReleased(released);
	}

	return true;
}

template <typename T>
void ImageGridComponent<T>::onMousePressed(int x, int y)
{
	const auto entry = std::find_if(mEntries.cbegin(), mEntries.cend(), [](const auto& item)
	    { return item.data.tile != nullptr && item.data.tile->isVisible() && item.data.tile->isMouseOver(); });

	const bool isOnTile = entry != mEntries.cend();
	const int item = (int)(entry - mEntries.cbegin());
	const bool selects = isOnTile && item != mCursor && mOptions->center == ES_GRID_NEVER;
	if (selects)
	{
		mCursor = item;
		selectTile(Vector3f::Zero());

		if (mCursorChangedCallback)
			mCursorChangedCallback(CURSOR_STOPPED);

		mLastCursor = mCursor;
	}

	es_grid_press(rustGrid(), x, y, isOnTile && !selects ? mCursor : -1, isOnTile);
	mWindow->setMouseCapture(this);
}

template <typename T>
void ImageGridComponent<T>::onMouseReleased(const EsGridReleased& released)
{
	mWindow->releaseMouseCapture();

	// A band goes to its nearest column, and the selection comes back into the window
	moveBand(ALLOWANIMATIONS);
	if (released.cursor != mCursor)
	{
		mCursor = released.cursor;
		onCursorChanged(CURSOR_STOPPED);
	}

	if (mOptions->center != ES_GRID_NEVER)
	{
		const int item = es_grid_middle(rustGrid());
		if (item >= 0)
			mCursor = item;
		else
		{
			mLastCursor = SAME_TILE;
			es_grid_realign(state());
		}

		onCursorChanged(CURSOR_STOPPED);
	}

	if (released.clicked >= 0 && released.clicked == mCursor)
		InputManager::getInstance()->sendMouseClick(mWindow, 1);
}

template <typename T>
void ImageGridComponent<T>::onMouseMove(int x, int y)
{
	if (!mWindow->hasMouseCapture(this))
		return;

	const EsGridDragged dragged = es_grid_drag(rustGrid(), x, y);
	if (dragged == ES_GRID_DRAGS_NOTHING)
		return;

	mEntriesDirty = true;
	if (dragged == ES_GRID_DRAGS_BAND)
		return;

	const int item = es_grid_middle(state());
	if (item < 0)
		return;

	mCursor = item;
	selectTile(Vector3f::Zero(), false);

	if (mCursorChangedCallback)
		mCursorChangedCallback(CURSOR_STOPPED);

	mLastCursor = mCursor;
}
