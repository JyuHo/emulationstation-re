// ImageGridComponent template implementation — groups.

template <typename T>
std::string ImageGridComponent<T>::getGroupKey(const typename IList<ImageGridData, T>::Entry& entry)
{
	IBindable* bindable = getBindable(entry);
	if (bindable == nullptr)
		return "";

	return bindable->getProperty(mGroupBy).toString();
}

// Reorders mEntries: order[k] = old index of the entry that takes position k. The cursor follows its entry.
template <typename T>
void ImageGridComponent<T>::applyEntryOrder(const std::vector<int>& order)
{
	const int count = (int)mEntries.size();

	std::vector<int> newPosition(count);
	std::vector<typename IList<ImageGridData, T>::Entry> sorted;
	sorted.reserve(count);

	for (int k = 0; k < count; k++)
	{
		newPosition[order[k]] = k;
		sorted.push_back(std::move(mEntries[order[k]]));
		sorted.back().data.tile = nullptr;   // tile positions are stale: they will be recreated
	}

	mEntries = std::move(sorted);

	mVisibleTiles.clear();
	mScrollLoopTiles.clear();

	if (mCursor >= 0 && mCursor < count)
		mCursor = newPosition[mCursor];

	mLastCursor = -1;
	mLastCursorState = CursorState::CURSOR_STOPPED;
	mEntriesDirty = true;
}

template <typename T>
std::string ImageGridComponent<T>::getSortValue(const typename IList<ImageGridData, T>::Entry& entry)
{
	IBindable* bindable = getBindable(entry);
	if (bindable == nullptr)
		return "";

	return bindable->getProperty(mSortBy).toString();
}

// Orders mEntries: contiguous groups (according to mGroupBy), then inner sort according to mSortBy, then original insertion order
// (stable sort, total order: the result does not depend on the current order). groupKeys[i] = group key of entry i,
// ignored if !grouped; it is permuted along with the entries. Returns true if the order changed.
template <typename T>
bool ImageGridComponent<T>::arrangeEntries(std::vector<std::string>& groupKeys, bool grouped)
{
	const size_t count = mEntries.size();

	std::vector<std::string> values(count);
	std::vector<EsGridTile> tiles;
	tiles.reserve(count);
	for (size_t i = 0; i < count; i++)
	{
		if (!mSortBy.empty())
			values[i] = getSortValue(mEntries[i]);

		tiles.push_back({ Utils::RustText::view(grouped ? std::string_view(groupKeys[i]) : std::string_view()), Utils::RustText::view(values[i]), mEntries[i].data.sourceIndex });
	}

	const auto first = Utils::RustText::views(mGroupsAtStart);
	const auto last = Utils::RustText::views(mGroupsAtEnd);
	const EsGridOrder rules = { grouped, mGroupSortByLabel, { first.data(), first.size() }, { last.data(), last.size() }, !mSortBy.empty(), mSortDescending };

	std::vector<int> order(count);
	if (!es_grid_sort({ tiles.data(), count }, &rules, order.data()))   // already in the wanted order, nothing moves
		return false;

	applyEntryOrder(order);
	mEntriesReordered = grouped || !mSortBy.empty();

	if (grouped)
	{
		std::vector<std::string> sortedKeys;
		sortedKeys.reserve(count);
		for (int entry : order)
			sortedKeys.push_back(std::move(groupKeys[entry]));

		groupKeys = std::move(sortedKeys);
	}

	return true;
}

// No groups and no sort: recovers the original insertion order. Returns true if the order changed.
template <typename T>
bool ImageGridComponent<T>::restoreEntryOrder()
{
	if (!mEntriesReordered)
		return false;

	mEntriesReordered = false;

	std::vector<std::string> noKeys;
	return arrangeEntries(noKeys, false);
}

template <typename T>
void ImageGridComponent<T>::ensureGroupText(size_t index)
{
	EsText text;
	const EsGridGroup group = es_grid_group(state(), index, &text);
	const std::string label = Utils::RustText::text(text);
	auto& header = mHeaders[index];

	if (mGroupTemplate != nullptr && mTheme)
		header = ImageGridGroupTemplate::create(mWindow, mGroupTemplate, label, group.count);
	else
	{
		auto title = std::make_shared<TextComponent>(mWindow);
		title->setVerticalAlignment(ALIGN_CENTER);   // default, overridable by the theme

		if (mTheme)
			title->applyTheme(mTheme, mName, "gridgroup", ThemeFlags::ALL & ~(ThemeFlags::POSITION | ThemeFlags::SIZE));

		title->setText(label);
		header = title;
	}

	header->setPosition(mOptions->padding[0], group.top + mOptions->padding[1]);
	header->setSize(mSize.x() - mOptions->padding[0] - mOptions->padding[2], mOptions->title);
}

template <typename T>
std::vector<T> ImageGridComponent<T>::getObjects()
{
	if (!mEntriesReordered)
		return IList<ImageGridData, T>::getObjects();

	// sourceIndex may have gaps (entries removed since): sort on it rather than index with it
	std::vector<const typename IList<ImageGridData, T>::Entry*> sorted;
	sorted.reserve(mEntries.size());
	for (const auto& entry : mEntries)
		sorted.push_back(&entry);

	std::sort(sorted.begin(), sorted.end(), [](const auto* a, const auto* b)
	    { return a->data.sourceIndex < b->data.sourceIndex; });

	std::vector<T> objects;
	objects.reserve(sorted.size());
	for (const auto* entry : sorted)
		objects.push_back(entry->object);

	return objects;
}
