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

// Position of the label in a list of pinned groups (case-insensitive), -1 if it is not in the list
template <typename T>
int ImageGridComponent<T>::findGroupLabel(const std::vector<std::string>& labels, const std::string& label)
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

template <typename T>
int ImageGridComponent<T>::getGroupAtStartIndex(const std::string& label)
{
	return findGroupLabel(mGroupsAtStart, label);
}

template <typename T>
int ImageGridComponent<T>::getGroupAtEndIndex(const std::string& label)
{
	return findGroupLabel(mGroupsAtEnd, label);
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
	const int count = (int)mEntries.size();

	std::vector<int> ranks(count, 0);

	if (grouped)
	{
		// Entries traversed in original insertion order, so that "first appearance" has a stable meaning
		std::vector<int> source(count);
		std::iota(source.begin(), source.end(), 0);
		std::stable_sort(source.begin(), source.end(), [this](int a, int b)
		    { return mEntries[a].data.sourceIndex < mEntries[b].data.sourceIndex; });

		std::unordered_map<std::string, int> rankByKey;
		std::vector<std::string> distinct;
		for (int idx : source)
			if (rankByKey.emplace(groupKeys[idx], (int)distinct.size()).second)
				distinct.push_back(groupKeys[idx]);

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
		auto endOfStart = std::stable_partition(distinct.begin(), distinct.end(), [this](const std::string& key)
		    { return getGroupAtStartIndex(key) >= 0; });
		std::stable_sort(distinct.begin(), endOfStart, [this](const std::string& a, const std::string& b)
		    { return getGroupAtStartIndex(a) < getGroupAtStartIndex(b); });

		auto firstAtEnd = std::stable_partition(endOfStart, distinct.end(), [this](const std::string& key)
		    { return getGroupAtEndIndex(key) < 0; });
		std::stable_sort(firstAtEnd, distinct.end(), [this](const std::string& a, const std::string& b)
		    { return getGroupAtEndIndex(a) < getGroupAtEndIndex(b); });

		// distinct is now in the final group order
		for (int g = 0; g < (int)distinct.size(); g++)
			rankByKey[distinct[g]] = g;

		for (int i = 0; i < count; i++)
			ranks[i] = rankByKey[groupKeys[i]];
	}

	std::vector<ImageGridSortKey> sortKeys;
	if (!mSortBy.empty())
	{
		sortKeys.reserve(count);
		for (int i = 0; i < count; i++)
			sortKeys.push_back(makeImageGridSortKey(getSortValue(mEntries[i])));
	}

	std::vector<int> order(count);
	std::iota(order.begin(), order.end(), 0);
	std::stable_sort(order.begin(), order.end(), [this, &ranks, &sortKeys](int a, int b)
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

		return mEntries[a].data.sourceIndex < mEntries[b].data.sourceIndex; });

	if (std::is_sorted(order.begin(), order.end()))   // already in the wanted order, nothing moves
		return false;

	applyEntryOrder(order);
	mEntriesReordered = true;

	if (grouped)
	{
		std::vector<std::string> sortedKeys;
		sortedKeys.reserve(count);
		for (int k = 0; k < count; k++)
			sortedKeys.push_back(std::move(groupKeys[order[k]]));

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

	std::vector<int> order(mEntries.size());
	std::iota(order.begin(), order.end(), 0);
	std::stable_sort(order.begin(), order.end(), [this](int a, int b)
	    { return mEntries[a].data.sourceIndex < mEntries[b].data.sourceIndex; });

	if (std::is_sorted(order.begin(), order.end()))
		return false;

	applyEntryOrder(order);
	return true;
}

template <typename T>
void ImageGridComponent<T>::ensureGroupText(ImageGridGroup& group)
{
	if (mGroupTemplate != nullptr && mTheme)
		group.header = ImageGridGroupTemplate::create(mWindow, mGroupTemplate, group.label, group.count);
	else
	{
		auto text = std::make_shared<TextComponent>(mWindow);
		text->setVerticalAlignment(ALIGN_CENTER);   // default, overridable by the theme

		if (mTheme)
			text->applyTheme(mTheme, mName, "gridgroup", ThemeFlags::ALL & ~(ThemeFlags::POSITION | ThemeFlags::SIZE));

		text->setText(group.label);
		group.header = text;
	}

	group.header->setPosition(mPadding.x(), group.y + mPadding.y());
	group.header->setSize(mSize.x() - mPadding.x() - mPadding.z(), mGroupHeaderHeight);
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
