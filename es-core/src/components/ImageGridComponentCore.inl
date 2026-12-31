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

	bool favorite = bindable ? bindable->getProperty("favorite").toBoolean() : false;
	const bool favoriteMedia = tile->hasFavoriteMedia();

	std::string label;
	es_grid_tile_label(Utils::RustText::view(name), favorite, favoriteMedia, &label, Utils::RustText::append);
	tile->setLabel(label);

	if (bindable != nullptr)
		tile->updateBindings(bindable);

	if (tile->hasItemTemplate())
		return;

	const std::string imagePath = entry.data.texturePath;
	const std::string marqueePath = bindable ? bindable->getProperty("marquee").toString() : "";
	const std::string videoPath = bindable ? bindable->getProperty("video").toString() : "";
	const bool cheevos = bindable ? bindable->getProperty("cheevos").toBoolean() : false;
	const bool folder = bindable ? bindable->getProperty("folder").toBoolean() : false;
	const bool virtualFolder = bindable ? bindable->getProperty("virtualfolder").toBoolean() : false;

	EsGridTileMediaInput input = {};
	input.label = Utils::RustText::view(name);
	input.imagePath = Utils::RustText::view(imagePath);
	input.marqueePath = Utils::RustText::view(marqueePath);
	input.videoPath = Utils::RustText::view(videoPath);
	input.defaultLogoBackground = Utils::RustText::view(mDefaultLogoBackgroundTexture);
	input.defaultGameTexture = Utils::RustText::view(mDefaultGameTexture);
	input.defaultFolderTexture = Utils::RustText::view(mDefaultFolderTexture);
	input.fileExists = [](void*, EsText path) -> bool
	{ return ResourceManager::getInstance()->fileExists(Utils::RustText::text(path)); };
	input.favorite = favorite;
	input.hasFavoriteMedia = favoriteMedia;
	input.isAudio = Utils::FileSystem::isAudio(imagePath);
	input.isVideo = Utils::FileSystem::isVideo(imagePath);
	input.preloadMedias = Settings::PreloadMedias();
	input.virtualFolder = virtualFolder;
	input.folder = folder;
	input.hasMarquee = tile->hasMarquee();
	input.isMinSizeTile = tile->isMinSizeTile();
	input.allowVideo = mAllowVideo;
	input.imageSource = static_cast<uint8_t>(mImageSource);

	std::string finalLabel, chosenImage, chosenMarquee, chosenVideo, forcedMarquee;
	EsGridTileMediaOutput output = {};
	output.label = &finalLabel;
	output.image = &chosenImage;
	output.marquee = &chosenMarquee;
	output.video = &chosenVideo;
	output.forceMarquee = &forcedMarquee;
	output.append = Utils::RustText::append;
	es_grid_tile_media(&input, &output);

	tile->setLabel(finalLabel);
	tile->setImage(chosenImage, output.imageIsDefault);
	if (output.hasForceMarquee)
		tile->forceMarquee(forcedMarquee);
	if (output.forceEmptyMarquee)
		tile->forceMarquee("");
	if (output.updateMarquee)
		tile->setMarquee(chosenMarquee);

	tile->setFavorite(favorite);
	tile->setCheevos(cheevos);

	if (output.videoHasDelay)
		tile->setVideo(chosenVideo, mVideoDelay);
	else
		tile->setVideo("");
}

template <typename T>
void ImageGridComponent<T>::resetGrid()
{
	mVisibleTiles.clear();
	mLayoutDirty = true;

	if (mGridSizeOverride.x() != 0 && mGridSizeOverride.y() != 0)
		std::copy_n(&mGridSizeOverride.x(), 2, mOptions->layout);

	measureGrid();
	es_grid_restart(rustGrid());
	mEntriesDirty = true;

	mLastCursor = -1;
	mLastCursorState = CursorState::CURSOR_STOPPED;
	onCursorChanged(CURSOR_STOPPED);
}

// Finds how many tiles there are on the screen, and their size
template <typename T>
void ImageGridComponent<T>::measureGrid()
{
	int32_t shown[2];
	es_grid_measure(state(), shown);

	if (shown[0] < 1)
		LOG(LogError) << "Theme defined grid X dimension below 1";
	if (shown[1] < 1)
		LOG(LogError) << "Theme defined grid Y dimension below 1";
}
