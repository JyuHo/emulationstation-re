// ImageGridComponent template implementation — layout.

template <typename T>
void ImageGridComponent<T>::computeLayout()
{
	mLayoutDirty = false;

	mHeaders.clear();

	if (!es_grid_has_groups(state()))
	{
		std::vector<std::string> noKeys;
		const bool changed = mSortBy.empty() ? restoreEntryOrder() : arrangeEntries(noKeys, false);

		es_grid_ungroup(rustGrid(), changed);
		if (changed)
			onCursorChanged(CURSOR_STOPPED);   // restart from the beginning and realign on the cursor

		return;
	}

	// Group keys, then physical grouping of entries with the same key
	std::vector<std::string> keys(mEntries.size());
	for (int i = 0; i < (int)mEntries.size(); i++)
		keys[i] = getGroupKey(mEntries[i]);

	const bool reordered = arrangeEntries(keys, true);
	const auto labels = Utils::RustText::views(keys);
	mHeaders.resize(es_grid_arrange(rustGrid(), { labels.data(), labels.size() }, reordered));
}

// The grid goes to its selected tile (animated or not)
template <typename T>
void ImageGridComponent<T>::moveGrid(bool animate)
{
	const EsGridMove move = es_grid_aim(state(), animate);
	if (move != ES_GRID_STAYS)
		mEntriesDirty = true;
	if (move != ES_GRID_SLIDES)
		return;

	auto go = [this](float t)
	{
		es_grid_go(state(), t);
		mEntriesDirty = true;
	};

	GuiComponent::cancelAnimation(2);
	GuiComponent::setAnimation(new LambdaAnimation(go, 250), 0, [go]
	    { go(1.0f); }, false, 2);
}

// Band mode: brings the band that has to move to its place (animated or not)
template <typename T>
void ImageGridComponent<T>::moveBand(bool animate)
{
	const EsGridMove move = es_grid_aim_band(state(), animate);
	if (move != ES_GRID_STAYS)
		mEntriesDirty = true;
	if (move != ES_GRID_SLIDES)
		return;

	auto go = [this](float t)
	{
		es_grid_go_band(state(), t);
		mEntriesDirty = true;
	};

	GuiComponent::cancelAnimation(3);
	GuiComponent::setAnimation(new LambdaAnimation(go, 200), 0, [go]
	    { go(1.0f); }, false, 3);
}

template <typename T>
void ImageGridComponent<T>::onSizeChanged()
{
	IList<ImageGridData, T>::onSizeChanged();

	if (mTheme == nullptr || mSize.x() <= 0 || mSize.y() <= 0)
		return;

	measureGrid();
	mEntriesDirty = true;
	mLayoutDirty = true;
}
