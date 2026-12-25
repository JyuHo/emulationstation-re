// ImageGridComponent template implementation — view.

template <typename T>
void ImageGridComponent<T>::topWindow(bool isTop)
{
	GuiComponent::topWindow(isTop);

	for (const auto& entry : mEntries)
		if (entry.data.tile != nullptr)
			entry.data.tile->topWindow(isTop);
}

template <typename T>
void ImageGridComponent<T>::setOpacity(unsigned char opacity)
{
	GuiComponent::setOpacity(opacity);

	for (const auto& entry : mEntries)
		if (entry.data.tile != nullptr)
			entry.data.tile->setOpacity(opacity);
}

template <typename T>
void ImageGridComponent<T>::onShow()
{
	GuiComponent::onShow();

	for (const auto& entry : mEntries)
		if (entry.data.tile != nullptr)
			entry.data.tile->onShow();
}

template <typename T>
void ImageGridComponent<T>::onHide()
{
	GuiComponent::onHide();

	for (const auto& entry : mEntries)
		if (entry.data.tile != nullptr)
			entry.data.tile->onHide();

	ensureVisibleTileExist();
	mEntriesDirty = false;
}

template <typename T>
void ImageGridComponent<T>::onScreenSaverActivate()
{
	GuiComponent::onScreenSaverActivate();

	for (const auto& entry : mEntries)
		if (entry.data.tile != nullptr)
			entry.data.tile->onScreenSaverActivate();
}

template <typename T>
void ImageGridComponent<T>::onScreenSaverDeactivate()
{
	GuiComponent::onScreenSaverDeactivate();

	for (const auto& entry : mEntries)
		if (entry.data.tile != nullptr)
			entry.data.tile->onScreenSaverDeactivate();
}

template <typename T>
void ImageGridComponent<T>::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	Transform4x4f trans = parentTrans * getTransform();
	Transform4x4f tileTrans = trans;

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	mScreenY = rect.y;
	mScreenScaleY = mSize.y() > 0 ? (float)rect.h / mSize.y() : 1.0f;

	if (Settings::DebugGrid())
	{
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF000033);

		for (const auto& tile : mVisibleTiles)
		{
			auto tt = trans * tile->getTransform();
			tt.translate(isVertical() ? 0 : -mCameraOffset, isVertical() ? -mCameraOffset : 0);

			Renderer::setMatrix(tt);
			Renderer::drawRect(0.0, 0.0, tile->getSize().x(), tile->getSize().y(), 0x00FF0033);
		}

		Renderer::setMatrix(parentTrans);
	}

	bool splittedRendering = (mAnimateSelection && mAutoLayout.x() != 0);

	Vector2i pos(rect.x, rect.y);
	Vector2i size(rect.w, rect.h);

	if (mAutoLayout == Vector2f::Zero() && mLastRowPartial)   // If the last row is partial in Retropie, extend clip to show the entire last row
		size.y() = (mTileSize + mMargin).y() * (mGridDimension.y() - 2 * EXTRAITEMS);

	Renderer::pushClipRect(pos, size);

	tileTrans.translate(isVertical() ? 0 : -mCameraOffset, isVertical() ? -mCameraOffset : 0);

	std::shared_ptr<GridTileComponent> selectedTile;

	for (const auto& scrollLoopTile : mScrollLoopTiles)
		scrollLoopTile.second->render(tileTrans);

	// Group labels (styled by <text name="gridgroup">), under the tiles so that the zoomed selected tile passes over them
	if (hasGroups())
	{
		for (size_t i = 0; i < mHeaders.size(); i++)
		{
			EsText label;
			float groupTop = es_groups_get(mGroups.get(), i, &label).top + mPadding.y();
			if (groupTop + mGroupHeaderHeight < mCameraOffset || groupTop > mCameraOffset + mSize.y())
				continue;

			if (mHeaders[i] == nullptr)
				ensureGroupText(i);

			mHeaders[i]->render(tileTrans);
		}
	}

	// Band mode: each band has its own horizontal offset
	const bool bands = hasBands();
	auto tileTransFor = [&](const std::shared_ptr<GridTileComponent>& tile) -> Transform4x4f
	{
		Transform4x4f t = tileTrans;
		if (bands)
			t.translate(-getBandScrollX(tile), 0.0f);

		return t;
	};

	for (const auto& tile : mVisibleTiles)
	{
		if (tile->isSelected())
		{
			selectedTile = tile;
			if (splittedRendering && tile->shouldSplitRendering())
				tile->renderBackground(tileTransFor(tile));
		}
		else
			tile->render(tileTransFor(tile));
	}

	// Render the selected image content on top of the others
	if (selectedTile != nullptr)
	{
		if (splittedRendering && selectedTile->shouldSplitRendering())
			selectedTile->renderContent(tileTransFor(selectedTile));
		else
			selectedTile->render(tileTransFor(selectedTile));
	}

	Renderer::popClipRect();

	listRenderTitleOverlay(trans);
	GuiComponent::renderChildren(trans);

	if (mScrollbar.isEnabled() && !mScrollLoop)
	{
		Vector3f pos = GuiComponent::getPosition();
		Vector2f sz = GuiComponent::getSize();

		if (isVertical())
		{
			pos.y() += mPadding.y();
			sz.y() -= mPadding.y() + mPadding.w();
		}
		else
		{
			pos.x() += mPadding.x();
			sz.x() -= mPadding.x() + mPadding.z();
		}

		auto scrollableSize = mTileSize + mMargin;

		mScrollbar.setContainerBounds(pos, sz, isVertical());

		float ss = isVertical() ? scrollableSize.y() : scrollableSize.x();
		mScrollbar.setRange(0, mTotalHeight + ss, ss);
		mScrollbar.setScrollPosition(mCameraOffset);
		mScrollbar.render(parentTrans);
	}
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
		if (elem->has("margin"))
		{
			auto margin = elem->get<Vector2f>("margin");
			if (abs(margin.x()) < 1 && abs(margin.y()) < 1)
				mMargin = margin * screen;
			else
				mMargin = margin;   // Pixel size
		}

		if (elem->has("padding"))
		{
			auto padding = elem->get<Vector4f>("padding");
			if (abs(padding.x()) < 1 && abs(padding.y()) < 1 && abs(padding.z()) < 1 && abs(padding.w()) < 1)
				mPadding = padding * Vector4f(screen.x(), screen.y(), screen.x(), screen.y());
			else
				mPadding = padding;   // Pixel size
		}

		if (elem->has("autoLayout"))
		{
			mAutoLayout = elem->get<Vector2f>("autoLayout");

			float screenProportion = (float)Renderer::getScreenWidth() / (float)Renderer::getScreenHeight();

			if (properties & ThemeFlags::SIZE && elem->has("size"))
			{
				Vector2f scale = GuiComponent::getParent() ? GuiComponent::getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
				auto size = elem->get<Vector2f>("size") * scale;
				if (size.y() != 0)
					screenProportion = size.x() / size.y();
			}

			float cellProportion = 1;
			if (elem->has("cellProportion"))
			{
				cellProportion = elem->get<float>("cellProportion");
				if (cellProportion == 0)
					cellProportion = 1;
			}

			if (mAutoLayout.y() == 0)
				mAutoLayout.y() = Math::round(mAutoLayout.x() / screenProportion * cellProportion);
			else if (mAutoLayout.x() == 0)
				mAutoLayout.x() = Math::round(mAutoLayout.y() * screenProportion / cellProportion);
		}

		if (elem->has("animateSelection"))
			mAnimateSelection = elem->get<bool>("animateSelection");

		if (elem->has("autoLayoutSelectedZoom"))
			mAutoLayoutZoom = elem->get<float>("autoLayoutSelectedZoom");

		if (elem->has("imageSource"))
		{
			auto direction = elem->get<std::string>("imageSource");
			if (direction == "image")
				mImageSource = IMAGE;
			else if (direction == "marquee")
				mImageSource = MARQUEE;
			else if (direction == "marqueeortext")
				mImageSource = MARQUEEORTEXT;
			else if (direction == "fanart")
				mImageSource = FANART;
			else if (direction == "titleshot")
				mImageSource = TITLESHOT;
			else if (direction == "boxart")
				mImageSource = BOXART;
			else if (direction == "cartridge")
				mImageSource = CARTRIDGE;
			else if (direction == "boxback")
				mImageSource = BOXBACK;
			else if (direction == "mix")
				mImageSource = MIX;
			else
				mImageSource = THUMBNAIL;
		}
		else
			mImageSource = THUMBNAIL;

		if (elem->has("scrollDirection"))
		{
			auto direction = elem->get<std::string>("scrollDirection");
			if (direction == "horizontal")
			{
				mCenterSelection = CenterSelection::PARTIAL;
				mScrollDirection = SCROLL_HORIZONTALLY;
			}
			else if (direction == "horizontalCenter")
			{
				mCenterSelection = CenterSelection::FULL;
				mScrollDirection = SCROLL_HORIZONTALLY;
			}
			else if (direction == "verticalCenter")
			{
				mCenterSelection = CenterSelection::FULL;
				mScrollDirection = SCROLL_VERTICALLY;
			}
			else
			{
				mCenterSelection = CenterSelection::NEVER;
				mScrollDirection = SCROLL_VERTICALLY;
			}
		}

		if (elem->has("showVideoAtDelay"))
		{
			mVideoDelay = elem->get<float>("showVideoAtDelay");
			mAllowVideo = (mVideoDelay >= 0);
		}
		else
			mAllowVideo = false;

		if (elem->has("centerSelection"))
		{
			if (!(elem->get<std::string>("centerSelection").compare("true")))
				mCenterSelection = CenterSelection::FULL;
			else if (!(elem->get<std::string>("centerSelection").compare("partial")))
				mCenterSelection = CenterSelection::PARTIAL;
			else
				mCenterSelection = CenterSelection::NEVER;
		}

		if (mCenterSelection != CenterSelection::NEVER && elem->has("scrollLoop"))
			mScrollLoop = (elem->get<bool>("scrollLoop"));
		else
			mScrollLoop = false;

		if (elem->has("gameImage"))
		{
			std::string path = elem->get<std::string>("gameImage");

			if (!ResourceManager::getInstance()->fileExists(path))
				LOG(LogWarning) << "Could not replace default game image, check path: " << path;
			else
			{
				std::string oldDefaultGameTexture = mDefaultGameTexture;
				mDefaultGameTexture = path;

				// mEntries are already loaded at this point,
				// so we need to update them with new game image texture
				for (auto it = mEntries.begin(); it != mEntries.end(); it++)
				{
					if ((*it).data.texturePath == oldDefaultGameTexture)
						(*it).data.texturePath = mDefaultGameTexture;
				}
			}
		}

		if (elem->has("folderImage"))
		{
			std::string path = elem->get<std::string>("folderImage");

			if (!ResourceManager::getInstance()->fileExists(path))
				LOG(LogWarning) << "Could not replace default folder image, check path: " << path;
			else
			{
				std::string oldDefaultFolderTexture = mDefaultFolderTexture;
				mDefaultFolderTexture = path;

				// mEntries are already loaded at this point,
				// so we need to update them with new folder image texture
				for (auto it = mEntries.begin(); it != mEntries.end(); it++)
				{
					if ((*it).data.texturePath == oldDefaultFolderTexture)
						(*it).data.texturePath = mDefaultFolderTexture;
				}
			}
		}

		if (elem->has("logoBackgroundImage"))
		{
			std::string path = elem->get<std::string>("logoBackgroundImage");

			if (!ResourceManager::getInstance()->fileExists(path))
				LOG(LogWarning) << "Could not replace default folder image, check path: " << path;
			else
			{
				std::string oldDefaultFolderTexture = mDefaultLogoBackgroundTexture;
				mDefaultLogoBackgroundTexture = path;

				// mEntries are already loaded at this point,
				// so we need to update them with new folder image texture
				for (auto it = mEntries.begin(); it != mEntries.end(); it++)
					if ((*it).data.texturePath == oldDefaultFolderTexture)
						(*it).data.texturePath = mDefaultLogoBackgroundTexture;
			}
		}

		if (elem->has("scrollSound"))
			mScrollSound = elem->get<std::string>("scrollSound");

		if (elem->has("groupBy"))
			mGroupBy = elem->get<std::string>("groupBy");

		mGroupTemplate = ImageGridGroupTemplate::find(elem);
		es_groups_clear(mGroups.get());
		mHeaders.clear();   // made with the previous theme

		if (elem->has("groupHeight"))
		{
			float height = elem->get<float>("groupHeight");
			mGroupHeaderHeight = (abs(height) < 1) ? height * screen.y() : height;   // same convention as margin
		}

		if (elem->has("groupSpacing"))
		{
			float spacing = elem->get<float>("groupSpacing");
			mGroupSpacing = (abs(spacing) < 1) ? spacing * screen.y() : spacing;
		}

		if (elem->has("groupBands"))
			mGroupBands = elem->get<bool>("groupBands");

		if (elem->has("sortDescending"))
			mSortDescending = elem->get<bool>("sortDescending");

		if (elem->has("groupsAtStart"))
			mGroupsAtStart = Utils::String::split(elem->get<std::string>("groupsAtStart"), ';', true);

		if (elem->has("groupsAtEnd"))
			mGroupsAtEnd = Utils::String::split(elem->get<std::string>("groupsAtEnd"), ';', true);

		if (elem->has("sortBy"))
			mSortBy = elem->get<std::string>("sortBy");

		mLayoutDirty = true;
	}

	// We still need to manually get the grid tile size here,
	// so we can recalculate the new grid dimension, and THEN (re)build the tiles
	elem = theme->getElement(view, "default", "gridtile");

	mTileSize = elem && elem->has("size") ? elem->get<Vector2f>("size") * screen : GridTileComponent::getDefaultTileSize();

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
