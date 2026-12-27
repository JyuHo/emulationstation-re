// ImageGridComponent template implementation — input.

template <typename T>
bool ImageGridComponent<T>::input(InputConfig* config, Input input)
{
	static const std::pair<const char*, EsGridKey> ARROWS[] = { { "up", ES_GRID_UP }, { "down", ES_GRID_DOWN }, { "left", ES_GRID_LEFT }, { "right", ES_GRID_RIGHT } };
	static const std::pair<const char*, EsGridKey> PAGES[] = { { "pageup", ES_GRID_PAGE_UP }, { "pagedown", ES_GRID_PAGE_DOWN } };

	const auto arrow = std::find_if(std::begin(ARROWS), std::end(ARROWS), [&](const auto& key)
	    { return config->isMappedLike(key.first, input); });
	const auto page = std::find_if(std::begin(PAGES), std::end(PAGES), [&](const auto& key)
	    { return config->isMappedTo(key.first, input); });
	if (arrow == std::end(ARROWS) && page == std::end(PAGES))
		return GuiComponent::input(config, input);

	if (input.value == 0)
	{
		es_grid_release_keys(state());
		stopScrolling();
		return GuiComponent::input(config, input);
	}

	if (mLayoutDirty && es_grid_has_groups(state()))
		computeLayout();   // may reorder entries

	const int move = es_grid_press_key(rustGrid(), arrow != std::end(ARROWS) ? arrow->second : page->second);
	if (move != 0)
		listInput(move);

	return true;
}

template <typename T>
void ImageGridComponent<T>::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	// Group headers are not children of the grid: their storyboards and nested components need it
	for (auto& header : mHeaders)
		if (header != nullptr)
			header->update(deltaTime);

	if (es_grid_hold(state(), deltaTime))
		longMouseClick.invoke([&](ILongMouseClickEvent* c)
		    { c->onLongMouseClick(this); });

	mScrollbar.update(deltaTime);

	listUpdate(deltaTime);

	if (mEntriesDirty)
	{
		ensureVisibleTileExist();
		mEntriesDirty = false;
	}

	for (const auto& tile : mVisibleTiles)
		tile->update(deltaTime);
}

template <typename T>
void ImageGridComponent<T>::unselectTiles(bool animate)
{
	auto tile = getSelectedTile();
	while (tile != nullptr)
	{
		tile->setSelected(false, animate, nullptr, true);
		tile = getSelectedTile();
	}
}

// Selects the tile of the cursor, whose background comes from another one. Returns false if there is no such tile yet
template <typename T>
bool ImageGridComponent<T>::selectTile(Vector3f from, bool startsVideo)
{
	if (mCursor < 0 || mCursor >= (int)mEntries.size() || mEntries[mCursor].data.tile == nullptr)
		return false;

	unselectTiles(true);

	Vector3f none = Vector3f::Zero();
	Vector3f* start = from == none ? nullptr : &from;
	mEntries[mCursor].data.tile->setSelected(true, true, mAnimateSelection ? start : &none, true, startsVideo);
	return true;
}

// Once the cursor has moved. Returns false if its tile was already the selected one
template <typename T>
bool ImageGridComponent<T>::selectCursorTile()
{
	const auto old = mLastCursor >= 0 && mLastCursor < (int)mEntries.size() ? mEntries[mLastCursor].data.tile : nullptr;
	const auto selected = mCursor >= 0 && mCursor < (int)mEntries.size() ? mEntries[mCursor].data.tile : nullptr;
	if (selected == nullptr)
		return true;

	if (selected->isSelected())
	{
		selected->startVideo();
		return false;
	}

	selectTile(old != nullptr && ALLOWANIMATIONS && mAnimateSelection ? old->getBackgroundPosition() : Vector3f::Zero());

	for (const auto& tile : mVisibleTiles)
		if (tile != selected && tile != old && tile->hasItemTemplate())
			tile->setSelected(false);

	return true;
}

template <typename T>
void ImageGridComponent<T>::onCursorChanged(const CursorState& cursorState)
{
	if (mEntries.size() == 0)
		return;

	if (mLayoutDirty)
		computeLayout();   // may reorder entries and move the cursor

	// Keyboard navigation in band mode: IList moved the cursor by ±1 entry, Rust reinterprets this step
	mCursor = es_grid_step(rustGrid(), mLastCursor);

	if (mCursor == mLastCursor && cursorState == mLastCursorState)
		return;

	mLastCursorState = cursorState;

	if (mLastCursor == mCursor)
	{
		if (cursorState == CURSOR_STOPPED && mCursorChangedCallback)
			mCursorChangedCallback(cursorState);

		return;
	}

	mScrollbar.onCursorChanged();

	const int previousCursor = mLastCursor;
	if (!selectCursorTile())
		mLastCursor = SAME_TILE;

	es_grid_select(rustGrid(), previousCursor);

	const bool isSame = mLastCursor == SAME_TILE;
	const bool jumps = !isSame && (mLastCursor < 0 || !ALLOWANIMATIONS);
	moveBand(!isSame && !jumps);
	if (jumps)
	{
		moveGrid(false);
		mEntriesDirty = true;
	}

	if (!isSame && mCursorChangedCallback)
		mCursorChangedCallback(cursorState);

	mLastCursor = mCursor;

	if (!jumps)
		moveGrid(ALLOWANIMATIONS);
}
