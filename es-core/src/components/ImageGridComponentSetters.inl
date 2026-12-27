// ImageGridComponent template implementation — how the entries are grouped and sorted, and the cursor in insertion order.

template <typename T>
void ImageGridComponent<T>::remakeTiles()
{
	for (auto& entry : mEntries)
		entry.data.tile = nullptr;

	resetGrid();
}

template <typename T>
void ImageGridComponent<T>::setGroupBy(const std::string& property, bool sortByLabel)
{
	if (mGroupBy == property && mGroupSortByLabel == sortByLabel)
		return;

	mGroupBy = property;
	mGroupSortByLabel = sortByLabel;
	mOptions->hasGroups = !mGroupBy.empty();

	remakeTiles();
}

template <typename T>
void ImageGridComponent<T>::setSortBy(const std::string& property, bool descending)
{
	if (mSortBy == property && mSortDescending == descending)
		return;

	mSortBy = property;
	mSortDescending = descending;

	remakeTiles();
}

template <typename T>
void ImageGridComponent<T>::setGroupsAtEnd(const std::vector<std::string>& labels)
{
	if (mGroupsAtEnd == labels)
		return;

	mGroupsAtEnd = labels;

	remakeTiles();
}

template <typename T>
void ImageGridComponent<T>::setGroupsAtStart(const std::vector<std::string>& labels)
{
	if (mGroupsAtStart == labels)
		return;

	mGroupsAtStart = labels;

	remakeTiles();
}

template <typename T>
void ImageGridComponent<T>::setGroupBands(bool bands)
{
	if (mOptions->hasBands == bands)
		return;

	mOptions->hasBands = bands;

	remakeTiles();
}

template <typename T>
int ImageGridComponent<T>::getCursorIndex()
{
	if (mEntriesReordered && mCursor >= 0 && mCursor < (int)mEntries.size())
		return mEntries[mCursor].data.sourceIndex;

	return mCursor;
}

template <typename T>
void ImageGridComponent<T>::setCursorIndex(int index, bool force)
{
	// common case: the entry stayed in place
	if (mEntriesReordered && index >= 0 && index < (int)mEntries.size() && mEntries[index].data.sourceIndex != index)
	{
		const auto entry = std::find_if(mEntries.cbegin(), mEntries.cend(), [index](const auto& item)
		    { return item.data.sourceIndex == index; });
		if (entry == mEntries.cend())
			return;

		index = (int)(entry - mEntries.cbegin());
	}

	IList<ImageGridData, T>::setCursorIndex(index, force);
}

template <typename T>
Vector3f ImageGridComponent<T>::getCameraOffset()
{
	const float camera = es_grid_camera(state());
	return mOptions->isVertical ? Vector3f(0, camera, 0) : Vector3f(camera, 0, 0);
}
