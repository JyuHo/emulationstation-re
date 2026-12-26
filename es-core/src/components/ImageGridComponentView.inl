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

// Where a tile is, once the grid and its band have scrolled
template <typename T>
Transform4x4f ImageGridComponent<T>::getTileTransform(const Transform4x4f& trans, const std::shared_ptr<GridTileComponent>& tile)
{
	Transform4x4f result = trans;
	result.translate(-getCameraOffset());
	result.translate(-es_grid_band_scroll(state(), tile->getPosition().y()), 0.0f);
	return result;
}

template <typename T>
void ImageGridComponent<T>::renderDebug(const Transform4x4f& trans)
{
	Renderer::setMatrix(trans);
	Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF000033);

	for (const auto& tile : mVisibleTiles)
	{
		Renderer::setMatrix(getTileTransform(trans, tile) * tile->getTransform());
		Renderer::drawRect(0.0, 0.0, tile->getSize().x(), tile->getSize().y(), 0x00FF0033);
	}
}

template <typename T>
void ImageGridComponent<T>::render(const Transform4x4f& parentTrans)
{
	const EsWidgetCanvas canvas = rustCanvas(this);
	Transform4x4f trans;
	if (!es_widget_render(rustGrid(), rustNumbers(parentTrans), &canvas, &trans.r0().x()))
		return;

	if (Settings::DebugGrid())
		renderDebug(trans);

	renderTiles(trans);
	es_widget_render_over(state(), rustNumbers(trans), &canvas);

	listRenderTitleOverlay(trans);
	GuiComponent::renderChildren(trans);

	if (mScrollbar.isEnabled() && !mOptions->isLoop)
		renderScrollbar(parentTrans);
}

template <typename T>
void ImageGridComponent<T>::renderTiles(const Transform4x4f& trans)
{
	Transform4x4f gridTrans = trans;
	gridTrans.translate(-getCameraOffset());

	for (const auto& scrollLoopTile : mScrollLoopTiles)
		scrollLoopTile.second->render(gridTrans);

	// Group labels (styled by <text name="gridgroup">), under the tiles so that the zoomed selected tile passes over them
	std::vector<size_t> titles;
	es_grid_titles(state(), &titles, [](void* out, size_t group)
	    { static_cast<std::vector<size_t>*>(out)->push_back(group); });
	for (const size_t group : titles)
	{
		if (mHeaders[group] == nullptr)
			ensureGroupText(group);

		mHeaders[group]->render(gridTrans);
	}

	const bool splittedRendering = mAnimateSelection && mOptions->layout[0] != 0;
	std::shared_ptr<GridTileComponent> selectedTile;

	for (const auto& tile : mVisibleTiles)
	{
		if (tile->isSelected())
		{
			selectedTile = tile;
			if (splittedRendering && tile->shouldSplitRendering())
				tile->renderBackground(getTileTransform(trans, tile));
		}
		else
			tile->render(getTileTransform(trans, tile));
	}

	// Render the selected image content on top of the others
	if (selectedTile != nullptr)
	{
		if (splittedRendering && selectedTile->shouldSplitRendering())
			selectedTile->renderContent(getTileTransform(trans, selectedTile));
		else
			selectedTile->render(getTileTransform(trans, selectedTile));
	}
}

template <typename T>
void ImageGridComponent<T>::renderScrollbar(const Transform4x4f& parentTrans)
{
	const int along = mOptions->isVertical ? 1 : 0;
	Vector3f pos = GuiComponent::getPosition();
	Vector2f sz = GuiComponent::getSize();
	pos[along] += mOptions->padding[along];
	sz[along] -= mOptions->padding[along] + mOptions->padding[along + 2];

	const float step = mOptions->tile[along] + mOptions->margin[along];
	mScrollbar.setContainerBounds(pos, sz, mOptions->isVertical);
	mScrollbar.setRange(0, es_grid_length(state()) + step, step);
	mScrollbar.setScrollPosition(es_grid_camera(state()));
	mScrollbar.render(parentTrans);
}
