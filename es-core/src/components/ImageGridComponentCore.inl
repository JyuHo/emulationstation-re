// ImageGridComponent template implementation — core.

template <typename T>
void ImageGridComponent<T>::add(const std::string& name, const std::string& imagePath, const T& obj)
{
	typename IList<ImageGridData, T>::Entry entry;
	entry.name = name;
	entry.object = obj;
	entry.data.texturePath = imagePath;
	entry.data.sourceIndex = mNextSourceIndex++;

	static_cast<IList<ImageGridData, T>*>(this)->add(entry);

	mEntriesDirty = true;
	mLayoutDirty = true;
}

template <typename T>
void ImageGridComponent<T>::clear()
{
	IList<ImageGridData, T>::clear();
	mNextSourceIndex = 0;
	mEntriesReordered = false;
	resetGrid();
}

template <typename T>
std::string ImageGridComponent<T>::getImage(const T& obj)
{
	IList<ImageGridData, T>* list = static_cast<IList<ImageGridData, T>*>(this);
	auto entry = list->findEntry(obj);
	if (entry != list->end())
		return (*entry).data.texturePath;

	return "";
}

template <typename T>
void ImageGridComponent<T>::setImage(const std::string& imagePath, const T& obj, bool force)
{
	IList<ImageGridData, T>* list = static_cast<IList<ImageGridData, T>*>(this);
	auto entry = list->findEntry(obj);
	if (entry != list->end() && (force || (*entry).data.texturePath != imagePath))
	{
		(*entry).data.texturePath = imagePath;

		// The tile is made again (with its selected state) at the next update. The old one leaves the
		// visible tiles: left there, it was drawn over the new one (the selected tile is drawn last)
		// and never freed.
		if ((*entry).data.tile != nullptr)
		{
			auto it = std::find(mVisibleTiles.cbegin(), mVisibleTiles.cend(), (*entry).data.tile);
			if (it != mVisibleTiles.cend())
				mVisibleTiles.erase(it);

			(*entry).data.tile = nullptr;
		}

		mEntriesDirty = true;
	}
}

template <typename T>
void ImageGridComponent<T>::setGridSizeOverride(Vector2f size)
{
	mGridSizeOverride = size;
}

template <typename T>
std::shared_ptr<GridTileComponent> ImageGridComponent<T>::getSelectedTile()
{
	for (auto tile : mVisibleTiles)
		if (tile->isSelected())
			return tile;

	for (const auto& entry : mEntries)
		if (entry.data.tile != nullptr)
			if (entry.data.tile->isSelected())
				return entry.data.tile;

	return nullptr;
}

template <typename T>
void ImageGridComponent<T>::loadTile(std::shared_ptr<GridTileComponent> tile, typename IList<ImageGridData, T>::Entry& entry)
{
	std::string name = entry.name;

	IBindable* bindable = getBindable(entry);

	// tile->setFavorite(entry.data.favorite); //	tile->setCheevos(entry.data.cheevos);
	bool favorite = bindable ? bindable->getProperty("favorite").toBoolean() : false;

	// Label
	if (!favorite || tile->hasFavoriteMedia())
	{
		// Remove favorite text glyph
		if (Utils::String::startsWith(name, _U("\uF006 ")))
			tile->setLabel(name.substr(4));
		else
			tile->setLabel(name);
	}
	else
		tile->setLabel(name);

	if (bindable != nullptr)
		tile->updateBindings(bindable);

	if (tile->hasItemTemplate())
		return;

	std::string imagePath = entry.data.texturePath;
	std::string marqueePath = bindable ? bindable->getProperty("marquee").toString() : "";   // entry.data.marqueePath;
	std::string videoPath = bindable ? bindable->getProperty("video").toString() : "";       // entry.data.marqueePath;

	if (Utils::FileSystem::isAudio(imagePath) && videoPath.empty())
	{
		videoPath = imagePath;

		if (ResourceManager::getInstance()->fileExists(":/mp3.jpg"))
			imagePath = ":/mp3.jpg";
	}
	else if (Utils::FileSystem::isVideo(imagePath) && videoPath.empty())
	{
		videoPath = imagePath;
		imagePath = "";
	}

	bool cheevos = bindable ? bindable->getProperty("cheevos").toBoolean() : false;
	bool folder = bindable ? bindable->getProperty("folder").toBoolean() : false;
	bool virtualFolder = bindable ? bindable->getProperty("virtualfolder").toBoolean() : false;

	bool preloadMedias = Settings::PreloadMedias();

	bool setMarquee = true;

	// Image
	if ((preloadMedias && !imagePath.empty()) || (!preloadMedias && ResourceManager::getInstance()->fileExists(imagePath)))
	{
		if (virtualFolder)
		{
			tile->setLabel("");

			if (!mDefaultLogoBackgroundTexture.empty() && tile->isMinSizeTile())
			{
				tile->setImage(mDefaultLogoBackgroundTexture);
				tile->forceMarquee(imagePath);
				setMarquee = false;
			}
			else
				tile->setImage(imagePath, true);
		}
		else
			tile->setImage(imagePath, false);

		if (mImageSource == MARQUEEORTEXT)
			tile->setLabel("");
	}
	else if (mImageSource == MARQUEEORTEXT)
		tile->setImage("");
	else if (folder)
		tile->setImage(mDefaultFolderTexture, mDefaultFolderTexture == ":/folder.svg");
	else
	{
		if (!mDefaultLogoBackgroundTexture.empty() && tile->hasMarquee() && !marqueePath.empty() && ResourceManager::getInstance()->fileExists(marqueePath))
			tile->setImage(mDefaultLogoBackgroundTexture);
		else
			tile->setImage(mDefaultGameTexture, mDefaultGameTexture == ":/cartridge.svg");
	}

	if (setMarquee)
	{
		if (!mDefaultLogoBackgroundTexture.empty() && tile->isMinSizeTile())
			tile->forceMarquee("");

		// Marquee
		if (tile->hasMarquee())
		{
			if ((preloadMedias && !marqueePath.empty()) || (!preloadMedias && ResourceManager::getInstance()->fileExists(marqueePath)))
				tile->setMarquee(marqueePath);
			else
				tile->setMarquee("");
		}
	}

	tile->setFavorite(favorite);
	tile->setCheevos(cheevos);

	// Video
	if (mAllowVideo)
	{
		if ((preloadMedias && !videoPath.empty()) || (!preloadMedias && ResourceManager::getInstance()->fileExists(videoPath)))
			tile->setVideo(videoPath, mVideoDelay);
		else
			tile->setVideo("");
	}
	else
		tile->setVideo("");
}

template <typename T>
void ImageGridComponent<T>::resetGrid()
{
	mVisibleTiles.clear();
	mLayoutDirty = true;
	mGroupCamera = 0;

	if (mGridSizeOverride.x() != 0 && mGridSizeOverride.y() != 0)
		mAutoLayout = mGridSizeOverride;

	calcGridDimension();

	float dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());

	mStartPosition = 0;
	if (mCenterSelection != CenterSelection::NEVER)
	{
		int dimScrollable = (isVertical() ? mGridDimension.y() : mGridDimension.x()) - 2 * EXTRAITEMS;
		mStartPosition -= (int)Math::floorf(dimScrollable / 2.0f);

		int centralCol = (int)(dimScrollable - 0.5) / 2;
		int maxCentralCol = (int)(dimScrollable) / 2;
		int firstVisibleCol = 0 / dimOpposite;   // mStartPosition

		int lastCol = ((mEntries.size() - 1) / dimOpposite);
		int lastScroll = std::max(0, (int)(lastCol + 1 - dimScrollable));

		int oldCol = 0;
		int col = 0;

		if ((col < centralCol || (col == 0 && col == centralCol)) && mCenterSelection == CenterSelection::PARTIAL)
			mStartPosition = 0;
		else if ((col - centralCol) > lastScroll && mCenterSelection == CenterSelection::PARTIAL && !mScrollLoop)
			mStartPosition = lastScroll * dimOpposite;
		else if ((maxCentralCol != centralCol && col == firstVisibleCol + maxCentralCol) || col == firstVisibleCol + centralCol)
		{
			if (col == firstVisibleCol + maxCentralCol)
				mStartPosition = (col - maxCentralCol) * dimOpposite;
			else
				mStartPosition = (col - centralCol) * dimOpposite;
		}
		else
		{
			if (oldCol == firstVisibleCol + maxCentralCol)
				mStartPosition = (col - maxCentralCol) * dimOpposite;
			else
				mStartPosition = (col - centralCol) * dimOpposite;
		}
	}

	auto tileDistance = mTileSize + mMargin;
	mCameraOffset = (isVertical() ? tileDistance.y() : tileDistance.x()) * (mStartPosition / dimOpposite);
	mEntriesDirty = true;

	mLastCursor = -1;
	mLastCursorState = CursorState::CURSOR_STOPPED;
	onCursorChanged(CURSOR_STOPPED);
}

// Calculate how much tiles of size mTileSize we can fit in a grid of size mSize using a margin of size mMargin
template <typename T>
void ImageGridComponent<T>::calcGridDimension()
{
	Vector2f gridDimension = (mSize + mMargin) / (mTileSize + mMargin);
	if (mAutoLayout.x() != 0 && mAutoLayout.y() != 0)
		gridDimension = mAutoLayout;

	mLastRowPartial = Math::floorf(gridDimension.y()) != gridDimension.y();
	mGridDimension = Vector2i((int)gridDimension.x(), Math::ceilf(gridDimension.y()));

	// Grid dimension validation
	if (mGridDimension.x() < 1)
		LOG(LogError) << "Theme defined grid X dimension below 1";
	if (mGridDimension.y() < 1)
		LOG(LogError) << "Theme defined grid Y dimension below 1";

	// Add extra tiles to both sides : Add EXTRAITEMS before, EXTRAITEMS after
	if (isVertical())
		mGridDimension.y() += 2 * EXTRAITEMS;
	else
		mGridDimension.x() += 2 * EXTRAITEMS;

	// Auto layout
	if (mAutoLayout.x() != 0 && mAutoLayout.y() != 0)
	{
		auto x = (mSize.x() - (mMargin.x() * (mAutoLayout.x() - 1)) - mPadding.x() - mPadding.z()) / (int)mAutoLayout.x();
		auto y = (mSize.y() - (mMargin.y() * (mAutoLayout.y() - 1)) - mPadding.y() - mPadding.w()) / (int)mAutoLayout.y();

		if (hasBands())
		{
			// Ratio as it would be without bands (the one wanted by the theme): we keep it
			const float ratio = (y > 0) ? x / y : 1.0f;

			const float rows = (float)(int)mAutoLayout.y();
			const float availableW = mSize.x() - mPadding.x() - mPadding.z();
			const float availableH = mSize.y() - mPadding.y() - mPadding.w();

			// Height: N × (header + tile) + (N-1) × (vertical margin + group spacing)
			y = (availableH - rows * mGroupHeaderHeight - (rows - 1) * (mMargin.y() + mGroupSpacing)) / rows;
			y = Math::max(1.0f, y);

			// Width derived from the height, to keep the tiles' shape
			auto tmpY = (availableH - (rows - 1) * mMargin.y()) / rows;
			x = Math::min(tmpY * ratio, availableW);

			// Fully visible columns (used for the bands' horizontal scroll)
			mGridDimension.x() = Math::max(1, (int)Math::floorf((availableW + mMargin.x()) / (x + mMargin.x())));
		}

		mTileSize = Vector2f(x, y);
	}
};
