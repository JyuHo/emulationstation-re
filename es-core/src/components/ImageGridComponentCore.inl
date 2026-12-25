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
	es_groups_set_camera(mGroups.get(), 0);

	if (mGridSizeOverride.x() != 0 && mGridSizeOverride.y() != 0)
		mAutoLayout = mGridSizeOverride;

	calcGridDimension();

	const EsGrid grid = getGrid();
	mStartPosition = es_grid_start(&grid, 0, 0, 0, (int)mEntries.size(), getCenter(), mScrollLoop);
	mCameraOffset = es_grid_camera(&grid, mStartPosition);
	mEntriesDirty = true;

	mLastCursor = -1;
	mLastCursorState = CursorState::CURSOR_STOPPED;
	onCursorChanged(CURSOR_STOPPED);
}

// Calculate how much tiles of size mTileSize we can fit in a grid of size mSize using a margin of size mMargin
template <typename T>
void ImageGridComponent<T>::calcGridDimension()
{
	const EsGridRequest request = { { mSize.x(), mSize.y() }, { mPadding.x(), mPadding.y(), mPadding.z(), mPadding.w() }, { mMargin.x(), mMargin.y() },
		{ mTileSize.x(), mTileSize.y() }, { mAutoLayout.x(), mAutoLayout.y() }, isVertical(), hasBands(), mGroupHeaderHeight, mGroupSpacing };
	const EsGrid grid = es_grid_new(&request);
	mLastRowPartial = grid.isCut;
	mGridDimension = Vector2i(grid.count[0], grid.count[1]);
	mTileSize = Vector2f(grid.tile[0], grid.tile[1]);

	// Grid dimension validation
	if (mGridDimension.x() - (isVertical() ? 0 : 2 * EXTRAITEMS) < 1)
		LOG(LogError) << "Theme defined grid X dimension below 1";
	if (mGridDimension.y() - (isVertical() ? 2 * EXTRAITEMS : 0) < 1)
		LOG(LogError) << "Theme defined grid Y dimension below 1";
};
