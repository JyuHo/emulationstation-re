// ImageGridComponent template implementation — input.

template <typename T>
bool ImageGridComponent<T>::input(InputConfig* config, Input input)
{
	if (input.value != 0)
	{
		int idx = isVertical() ? 0 : 1;
		float dimScrollable = isVertical() ? mGridDimension.y() - 2 * EXTRAITEMS : mGridDimension.x() - 2 * EXTRAITEMS;

		Vector2i dir = Vector2i::Zero();

		if (config->isMappedLike("up", input))
			dir[1 ^ idx] = -1;
		else if (config->isMappedLike("down", input))
			dir[1 ^ idx] = 1;
		else if (config->isMappedLike("left", input))
			dir[0 ^ idx] = -1;
		else if (config->isMappedLike("right", input))
			dir[0 ^ idx] = 1;
		else if (config->isMappedTo("pageup", input))
		{
			if (isVertical())
				dir[1 ^ idx] = -dimScrollable;
			else
				dir[0 ^ idx] = -dimScrollable;
		}
		else if (config->isMappedTo("pagedown", input))
		{
			if (isVertical())
				dir[1 ^ idx] = dimScrollable;
			else
				dir[0 ^ idx] = dimScrollable;
		}

		if (dir != Vector2i::Zero())
		{
			if (hasBands())
			{
				// Speed ±1: IList replays this step on every tick, onCursorChanged converts it
				// (bounded to the band horizontally, band jump vertically)
				mBandAxis = (dir.y() != 0) ? 2 : 1;

				int amount = (dir.y() != 0) ? dir.y() : dir.x();
				mBandStep = Math::max(1, std::abs(amount));

				listInput(amount < 0 ? -1 : 1);
			}
			else if (hasGroups())
			{
				// Partial rows at the end of a group break index arithmetic: we navigate by rows
				int delta = dir.x();
				if (dir.y() != 0)
				{
					int target = moveByRows(dir.y());   // may reorder entries: mCursor is read after the call
					delta = target - mCursor;
				}

				if (delta != 0)
					listInput(delta);
			}
			else if (isVertical())
				listInput(dir.x() + dir.y() * mGridDimension.x());
			else
				listInput(dir.x() + dir.y() * mGridDimension.y());

			return true;
		}
	}
	else
	{
		if (config->isMappedLike("up", input) || config->isMappedLike("down", input) ||
		    config->isMappedLike("left", input) || config->isMappedLike("right", input) ||
		    config->isMappedTo("pagedown", input) || config->isMappedTo("pageup", input))
		{
			mBandAxis = 0;
			stopScrolling();
		}
	}

	return GuiComponent::input(config, input);
}

template <typename T>
void ImageGridComponent<T>::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	// Group headers are not children of the grid: their storyboards and nested components need it
	for (auto& group : mGroups)
		if (group.header != nullptr)
			group.header->update(deltaTime);

	if (mTimeHoldingButton >= 0)
	{
		mTimeHoldingButton += deltaTime;

		if (mTimeHoldingButton >= HOLD_TIME)
		{
			mTimeHoldingButton = -1;
			mPressedCursor = -1;
			mPressedPoint = Vector2i(-1, -1);

			longMouseClick.invoke([&](ILongMouseClickEvent* c)
			    { c->onLongMouseClick(this); });
		}
	}

	mScrollbar.update(deltaTime);

	listUpdate(deltaTime);

	if (mEntriesDirty)
	{
		ensureVisibleTileExist();
		mEntriesDirty = false;
	}

	for (const auto& tile : mVisibleTiles)
		tile->update(deltaTime);
	/*
	for (auto entry : mEntries)
	    if (entry.data.tile != nullptr && entry.data.tile->isVisible())
	        entry.data.tile->update(deltaTime);
	*/
}

template <typename T>
void ImageGridComponent<T>::onCursorChanged(const CursorState& state)
{
	if (mEntries.size() == 0)
		return;

	if (mLayoutDirty)
		computeLayout();   // may reorder entries and move the cursor

	// Keyboard navigation in band mode: IList moved the cursor by ±1 entry, we reinterpret this step
	if (hasBands() && mBandAxis != 0 && mLastCursor >= 0 && mLastCursor < (int)mEntries.size() && std::abs(mCursor - mLastCursor) == 1)
		mCursor = remapBandMove(mLastCursor, mBandAxis, (mCursor - mLastCursor) * mBandStep);

	if (mCursor == mLastCursor && state == mLastCursorState)
		return;

	mLastCursorState = state;

	if (mLastCursor == mCursor)
	{
		if (state == CURSOR_STOPPED && mCursorChangedCallback)
			mCursorChangedCallback(state);

		return;
	}

	mScrollbar.onCursorChanged();

	bool direction = mCursor >= mLastCursor;
	bool isScrollLooping = false;

	if (mScrollLoop)
	{
		int diff = direction ? mCursor - mLastCursor : mLastCursor - mCursor;
		if (mScrollLoop && diff == (int)mEntries.size() - 1)
		{
			direction = !direction;
			isScrollLooping = true;
		}
	}

	float dimScrollable = isVertical() ? mGridDimension.y() - 2 * EXTRAITEMS : mGridDimension.x() - 2 * EXTRAITEMS;
	float dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());

	int centralCol = (int)(dimScrollable - 0.5) / 2;
	int maxCentralCol = (int)(dimScrollable) / 2;

	int oldCol = (mLastCursor / dimOpposite);
	int col = (mCursor / dimOpposite);

	int lastCol = ((mEntries.size() - 1) / dimOpposite);

	int lastScroll = std::max(0, (int)(lastCol + 1 - dimScrollable));

	Vector3f oldPos = Vector3f::Zero();

	if (mLastCursor >= 0 && mLastCursor < (int)mEntries.size() && mEntries[mLastCursor].data.tile != nullptr)
	{
		if (ALLOWANIMATIONS && mAnimateSelection)
			oldPos = mEntries[mLastCursor].data.tile->getBackgroundPosition();
	}

	if (mCursor >= 0 && mCursor < (int)mEntries.size() && mEntries[mCursor].data.tile != nullptr)
	{
		if (!mEntries[mCursor].data.tile->isSelected())
		{
			auto selectedTile = getSelectedTile();
			while (selectedTile != nullptr)
			{
				selectedTile->setSelected(false, true, nullptr, true);
				selectedTile = getSelectedTile();
			}

			if (!mAnimateSelection)
			{
				oldPos = Vector3f(0, 0);
				mEntries[mCursor].data.tile->setSelected(true, true, &oldPos, true);
			}
			else
				mEntries[mCursor].data.tile->setSelected(true, true, oldPos == Vector3f::Zero() ? nullptr : &oldPos, true);

			auto selected = mEntries[mCursor].data.tile;
			auto old = mLastCursor >= 0 && mLastCursor < (int)mEntries.size() ? mEntries[mLastCursor].data.tile : nullptr;

			for (const auto& tile : mVisibleTiles)
				if (tile != selected && tile != old)
					if (tile->hasItemTemplate())
						tile->setSelected(false);
		}
		else
		{
			mLastCursor = -9999;
			mEntries[mCursor].data.tile->startVideo();
		}
	}

	int firstVisibleCol = mStartPosition / dimOpposite;

	auto oldStartPosition = mStartPosition;

	if (mCenterSelection == CenterSelection::NEVER)
	{
		if (col == 0)
			mStartPosition = 0;
		if (col < firstVisibleCol)
			mStartPosition = col * dimOpposite;
		else if (col >= firstVisibleCol + dimScrollable)
			mStartPosition = (col - dimScrollable + 1) * dimOpposite;
	}
	else
	{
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

	float newCameraOffset = mCameraOffset;

	if (hasGroups())
		newCameraOffset = getGroupedCameraOffset();
	else if (mStartPosition != oldStartPosition)
	{
		auto tileDistance = mTileSize + mMargin;
		newCameraOffset = (isVertical() ? tileDistance.y() : tileDistance.x()) * (mStartPosition / dimOpposite);
	}

	if (hasBands())
		scrollBandToCursor(mLastCursor >= 0 && mLastCursor != -9999 && ALLOWANIMATIONS);

	auto lastCursor = mLastCursor;

	if (lastCursor != -9999 && (lastCursor < 0 || !ALLOWANIMATIONS))
	{
		mCameraOffset = newCameraOffset;
		mEntriesDirty = true;

		if (mCursorChangedCallback)
			mCursorChangedCallback(state);

		mLastCursor = mCursor;

		return;
	}

	if (lastCursor != -9999)
	{
		if (mCursorChangedCallback)
			mCursorChangedCallback(state);
	}

	if (isScrollLooping)
	{
		Vector2f tileDistance = mTileSize + mMargin;
		int totalCols = ((Math::max(0, mEntries.size() - 1)) / dimOpposite);
		float totalSize = (isVertical() ? tileDistance.y() : tileDistance.x()) * (totalCols + 1);

		if (direction)
			mCameraOffset -= totalSize;
		else
			mCameraOffset += totalSize;

		mEntriesDirty = true;
	}

	mLastCursor = mCursor;

	if (newCameraOffset != mCameraOffset)
	{
		if (ALLOWANIMATIONS)
		{
			float oldCameraoffset = mCameraOffset;

			auto func = [this, newCameraOffset, oldCameraoffset](float t)
			{
				t -= 1;   // cubic ease out
				float pct = Math::lerp(0, 1, t * t * t + 1);

				mCameraOffset = newCameraOffset * pct + oldCameraoffset * (1.0 - pct);
				mEntriesDirty = true;
			};

			((GuiComponent*)this)->setAnimation(new LambdaAnimation(func, 250), 0, [this, newCameraOffset]
			    {
				mCameraOffset = newCameraOffset;
				mEntriesDirty = true; }, false, 2);
		}
		else
		{
			mCameraOffset = newCameraOffset;
			mEntriesDirty = true;
		}
	}
}

template <typename T>
bool ImageGridComponent<T>::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	auto ret = GuiComponent::hitTest(x, y, parentTransform, pResult);

	Transform4x4f trans = parentTransform * getTransform();

	trans.translate(isVertical() ? 0 : -mCameraOffset, isVertical() ? -mCameraOffset : 0);

	for (const auto& tile : mVisibleTiles)
	{
		if (hasBands())
		{
			Transform4x4f bandTrans = trans;
			bandTrans.translate(-getBandScrollX(tile), 0.0f);
			tile->hitTest(x, y, bandTrans, pResult);
		}
		else
			tile->hitTest(x, y, trans, pResult);
	}

	return ret;
}

template <typename T>
bool ImageGridComponent<T>::onMouseWheel(int delta)
{
	float dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());

	auto newCursor = hasGroups() ? moveByRows(-delta) : mCursor - delta * dimOpposite;
	/*
	if (newCursor < 0)
	    newCursor += mEntries.size();
	else if (newCursor >= mEntries.size())
	    newCursor -= mEntries.size();
	*/
	if (mScrollLoop)
	{
		if (newCursor < 0)
			newCursor += mEntries.size();
		else if (newCursor >= mEntries.size())
			newCursor -= mEntries.size();
	}
	else
	{
		if (newCursor < 0)
			newCursor = 0;
		else if (newCursor >= mEntries.size())
			newCursor = mEntries.size() - 1;
	}

	if (newCursor != mCursor && newCursor >= 0 && newCursor < mEntries.size())
	{
		mCursor = newCursor;
		onCursorChanged(CURSOR_STOPPED);
	}

	return true;
}

template <typename T>
bool ImageGridComponent<T>::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button == 1)
	{
		mTimeHoldingButton = -1;

		if (pressed)
		{
			mPressedCursor = -1;

			std::shared_ptr<GridTileComponent> hotTile;

			int tileIndex = 0;

			for (const auto& entry : mEntries)
			{
				if (entry.data.tile != nullptr && entry.data.tile->isVisible() && entry.data.tile->isMouseOver())
				{
					hotTile = entry.data.tile;
					break;
				}

				tileIndex++;
			}

			if (hotTile)
			{
				auto cursor = tileIndex;
				if (cursor != mCursor && mCenterSelection == CenterSelection::NEVER)
				{
					mCursor = cursor;

					if (mCursor >= 0 && mCursor < (int)mEntries.size() && mEntries[mCursor].data.tile != nullptr)
					{
						auto selectedTile = getSelectedTile();
						while (selectedTile != nullptr)
						{
							selectedTile->setSelected(false, true, nullptr, true);
							selectedTile = getSelectedTile();
						}

						Vector3f oldPos = Vector3f::Zero();
						mEntries[mCursor].data.tile->setSelected(true, true, mAnimateSelection ? nullptr : &oldPos, true);
					}

					if (mCursorChangedCallback)
						mCursorChangedCallback(CURSOR_STOPPED);

					mLastCursor = mCursor;
				}
				else
					mPressedCursor = mCursor;

				mTimeHoldingButton = 0;
			}

			mIsDragging = false;
			mPressedPoint = Vector2i(x, y);
			mDragAxis = 0;
			mDragBand = hasBands() ? getBandAtScreenY(y) : -1;
			mWindow->setMouseCapture(this);
		}
		else if (mWindow->hasMouseCapture(this))
		{
			mWindow->releaseMouseCapture();

			auto btnDownCursor = mPressedCursor;
			mPressedCursor = -1;
			mPressedPoint = Vector2i(-1, -1);

			if (hasBands() && mDragAxis == 1)
				endBandDrag();

			mDragAxis = 0;

			if (mCenterSelection != CenterSelection::NEVER)
			{
				float dimScrollable = isVertical() ? mGridDimension.y() - 2 * EXTRAITEMS : mGridDimension.x() - 2 * EXTRAITEMS;
				float dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());

				float tileDist = isVertical() ? (mTileSize + mMargin).y() : (mTileSize + mMargin).x();
				int newCursor = ((mCameraOffset + tileDist * dimScrollable / 2.0f) * dimOpposite) / tileDist;

				if (mCursor != newCursor && newCursor >= 0 && newCursor < (int)mEntries.size())
				{
					mCursor = newCursor;
					onCursorChanged(CURSOR_STOPPED);
				}
				else
				{
					mLastCursor = -9999;
					mStartPosition = -9999;
					onCursorChanged(CURSOR_STOPPED);
				}
			}

			auto dragging = mIsDragging;
			mIsDragging = false;

			if (!dragging && btnDownCursor == mCursor)
				InputManager::getInstance()->sendMouseClick(mWindow, 1);
		}

		return true;
	}

	return false;
}

template <typename T>
void ImageGridComponent<T>::onMouseMove(int x, int y)
{
	if (mPressedPoint.x() != -1 && mPressedPoint.y() != -1 && mWindow->hasMouseCapture(this))
	{
		if (hasBands())
		{
			// Band mode: the gesture axis is decided after a few pixels
			const int dx = mPressedPoint.x() - x;
			const int dy = mPressedPoint.y() - y;

			if (mDragAxis == 0)
			{
				if (std::abs(dx) < 8 && std::abs(dy) < 8)
					return;   // not a drag yet: the click is still possible

				mDragAxis = std::abs(dx) > std::abs(dy) ? 1 : 2;

				if (mDragAxis == 1)
					((GuiComponent*)this)->cancelAnimation(3);   // stops the band animation
			}

			if (mDragAxis == 1)
			{
				mIsDragging = true;
				mTimeHoldingButton = -1;

				dragBand(dx);
				mPressedPoint = Vector2i(x, y);
				return;
			}
		}

		mIsDragging = true;
		mTimeHoldingButton = -1;

		if (isVertical())
			mCameraOffset += mPressedPoint.y() - y;
		else
			mCameraOffset += mPressedPoint.x() - x;

		if (mCenterSelection == CenterSelection::NEVER)
		{
			if (mCameraOffset < 0)
				mCameraOffset = 0;

			if (mCameraOffset > mTotalHeight)
				mCameraOffset = mTotalHeight;
		}
		else
		{

			float dimScrollable = isVertical() ? mGridDimension.y() - 2 * EXTRAITEMS : mGridDimension.x() - 2 * EXTRAITEMS;
			float dimOpposite = Math::max(1, isVertical() ? mGridDimension.x() : mGridDimension.y());
			float tileDist = isVertical() ? (mTileSize + mMargin).y() : (mTileSize + mMargin).x();

			float min = tileDist * (float)(int)(dimScrollable / 2);

			int totalToScroll = mTotalHeight + tileDist;

			if (mScrollLoop)
			{
				if (mCameraOffset < -min)
					mCameraOffset += totalToScroll + tileDist;

				if (mCameraOffset > totalToScroll - min)
					mCameraOffset -= totalToScroll + tileDist;
			}
			else
			{
				if (mCameraOffset < -min)
					mCameraOffset = -min;

				if (mCameraOffset > mTotalHeight)
					mCameraOffset = mTotalHeight;
			}

			int newCursor = ((mCameraOffset + tileDist * dimScrollable / 2.0f) * dimOpposite) / tileDist;

			if (mCursor != newCursor && newCursor >= 0 && newCursor < (int)mEntries.size())
			{
				mCursor = newCursor;
				if (mCursor >= 0 && mCursor < (int)mEntries.size() && mEntries[mCursor].data.tile != nullptr)
				{
					auto selectedTile = getSelectedTile();
					while (selectedTile != nullptr)
					{
						selectedTile->setSelected(false, true, nullptr, true);
						selectedTile = getSelectedTile();
					}

					Vector3f oldPos = Vector3f::Zero();
					mEntries[mCursor].data.tile->setSelected(true, true, mAnimateSelection ? nullptr : &oldPos, true, false);
				}

				if (mCursorChangedCallback)
					mCursorChangedCallback(CURSOR_STOPPED);

				mLastCursor = mCursor;
			}
		}

		mGroupCamera = mCameraOffset;

		mEntriesDirty = true;
		mPressedPoint = Vector2i(x, y);
	}
}
