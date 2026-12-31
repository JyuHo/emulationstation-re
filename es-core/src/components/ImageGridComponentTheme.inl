// ImageGridComponent template implementation — theme.

template <typename T>
void ImageGridComponent<T>::applyThemeLayout(const ThemeData::ThemeElement* elem, bool hasSize)
{
	Vector2f screen = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	if (elem->has("margin"))
	{
		auto margin = elem->get<Vector2f>("margin");
		if (es_grid_margin_scales(&margin.x()))
			margin = margin * screen;
		std::copy_n(&margin.x(), 2, mOptions->margin);
	}

	if (elem->has("padding"))
	{
		auto padding = elem->get<Vector4f>("padding");
		if (es_grid_padding_scales(&padding.x()))
			padding = padding * Vector4f(screen.x(), screen.y(), screen.x(), screen.y());
		std::copy_n(&padding.x(), 4, mOptions->padding);
	}

	if (elem->has("autoLayout"))
	{
		const auto layout = elem->get<Vector2f>("autoLayout");
		float screenProportion = (float)Renderer::getScreenWidth() / (float)Renderer::getScreenHeight();

		if (hasSize && elem->has("size"))
		{
			Vector2f scale = GuiComponent::getParent() ? GuiComponent::getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
			auto size = elem->get<Vector2f>("size") * scale;
			if (size.y() != 0)
				screenProportion = size.x() / size.y();
		}

		const bool hasCell = elem->has("cellProportion");
		const float layoutIn[2] = { layout.x(), layout.y() };
		float layoutOut[2];
		es_grid_auto_layout(layoutIn, screenProportion, hasCell, hasCell ? elem->get<float>("cellProportion") : 0.0f, layoutOut);
		std::copy_n(layoutOut, 2, mOptions->layout);
	}
}

template <typename T>
void ImageGridComponent<T>::applyThemeSource(const ThemeData::ThemeElement* elem)
{
	if (elem->has("animateSelection"))
		mAnimateSelection = elem->get<bool>("animateSelection");

	if (elem->has("autoLayoutSelectedZoom"))
		mAutoLayoutZoom = elem->get<float>("autoLayoutSelectedZoom");

	if (elem->has("imageSource"))
		mImageSource = static_cast<ImageSource>(es_grid_image_source(Utils::RustText::view(elem->get<std::string>("imageSource"))));
	else
		mImageSource = THUMBNAIL;

	if (elem->has("showVideoAtDelay"))
	{
		mVideoDelay = elem->get<float>("showVideoAtDelay");
		mAllowVideo = es_grid_video_delay_allowed(mVideoDelay);
	}
	else
		mAllowVideo = false;

	if (elem->has("scrollSound"))
		mScrollSound = elem->get<std::string>("scrollSound");
}

template <typename T>
void ImageGridComponent<T>::applyThemeScroll(const ThemeData::ThemeElement* elem)
{
	if (elem->has("scrollDirection"))
	{
		const EsGridScrollDirection direction = es_grid_scroll_direction(Utils::RustText::view(elem->get<std::string>("scrollDirection")));
		mOptions->center = static_cast<EsGridCenter>(direction.center);
		mOptions->isVertical = direction.isVertical;
	}

	if (elem->has("centerSelection"))
		mOptions->center = static_cast<EsGridCenter>(es_grid_center_selection(Utils::RustText::view(elem->get<std::string>("centerSelection"))));

	const bool hasLoop = mOptions->center != ES_GRID_NEVER && elem->has("scrollLoop");
	mOptions->isLoop = es_grid_scroll_loop(static_cast<uint8_t>(mOptions->center), hasLoop, hasLoop && elem->get<bool>("scrollLoop"));
}

// The entries are already loaded at this point: those that have the old image take the new one
template <typename T>
void ImageGridComponent<T>::applyThemeImages(const ThemeData::ThemeElement* elem)
{
	const std::pair<const char*, std::string*> images[] = { { "gameImage", &mDefaultGameTexture }, { "folderImage", &mDefaultFolderTexture }, { "logoBackgroundImage", &mDefaultLogoBackgroundTexture } };
	for (const auto& [property, texture] : images)
	{
		if (!elem->has(property))
			continue;

		const std::string path = elem->get<std::string>(property);
		if (!ResourceManager::getInstance()->fileExists(path))
		{
			LOG(LogWarning) << "Could not replace the default image of " << property << ", check path: " << path;
			continue;
		}

		const std::string old = *texture;
		*texture = path;
		for (auto& entry : mEntries)
			if (entry.data.texturePath == old)
				entry.data.texturePath = path;
	}
}

template <typename T>
void ImageGridComponent<T>::applyThemeGroups(const ThemeData::ThemeElement* elem)
{
	Vector2f screen = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	if (elem->has("groupBy"))
		mGroupBy = elem->get<std::string>("groupBy");
	mOptions->hasGroups = !mGroupBy.empty();

	mGroupTemplate = ImageGridGroupTemplate::find(elem);
	es_grid_ungroup(state(), false);
	mHeaders.clear();   // made with the previous theme

	if (elem->has("groupHeight"))
		mOptions->title = es_grid_scaled_dimension(elem->get<float>("groupHeight"), screen.y());

	if (elem->has("groupSpacing"))
		mOptions->spacing = es_grid_scaled_dimension(elem->get<float>("groupSpacing"), screen.y());

	if (elem->has("groupBands"))
		mOptions->hasBands = elem->get<bool>("groupBands");

	if (elem->has("sortDescending"))
		mSortDescending = elem->get<bool>("sortDescending");

	if (elem->has("groupsAtStart"))
		mGroupsAtStart = Utils::String::split(elem->get<std::string>("groupsAtStart"), ';', true);

	if (elem->has("groupsAtEnd"))
		mGroupsAtEnd = Utils::String::split(elem->get<std::string>("groupsAtEnd"), ';', true);

	if (elem->has("sortBy"))
		mSortBy = elem->get<std::string>("sortBy");
}

template <typename T>
void ImageGridComponent<T>::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	// Keep the theme pointer to apply it on the tiles later on
	mTheme = nullptr;

	// Apply theme to GuiComponent but not size property, which will be applied at the end of this function
	GuiComponent::applyTheme(theme, view, element, properties ^ ThemeFlags::SIZE);

	Vector2f screen = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	mScrollbar.fromTheme(theme, view, element, "imagegrid");

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "imagegrid");
	if (elem)
	{
		applyThemeLayout(elem, properties & ThemeFlags::SIZE);
		applyThemeSource(elem);
		applyThemeScroll(elem);
		applyThemeImages(elem);
		applyThemeGroups(elem);

		mLayoutDirty = true;
	}

	// We still need to manually get the grid tile size here,
	// so we can recalculate the new grid dimension, and THEN (re)build the tiles
	elem = theme->getElement(view, "default", "gridtile");

	const Vector2f tileSize = elem && elem->has("size") ? elem->get<Vector2f>("size") * screen : GridTileComponent::getDefaultTileSize();
	std::copy_n(&tileSize.x(), 2, mOptions->tile);

	// Apply size property, will trigger a call to onSizeChanged() which will build the tiles
	GuiComponent::applyTheme(theme, view, element, ThemeFlags::SIZE | ThemeFlags::Z_INDEX);

	// Keep the theme pointer to apply it on the tiles later on
	mTheme = theme;

	// Trigger the call manually if the theme have no "imagegrid" element
	resetGrid();

	if (mEntries.size())
	{
		for (auto& entry : mEntries)
		{
			if (entry.data.tile != nullptr && entry.data.tile->isVisible())
				mVisibleTiles.push_back(entry.data.tile);
		}
	}
}
