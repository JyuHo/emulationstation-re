#pragma once

#include "components/TextListComponent.h"

template <typename T>
// Hit testing resolves the row under the pointer and remembers the mouse
// capture state used by dragging.
bool TextListComponent<T>::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	Transform4x4f trans = parentTransform * getTransform();

	bool ret = false;

	mHotRow = -1;

	auto rect = Renderer::getScreenRect(trans, getSize(), true);
	if (x != -1 && y != -1 && rect.contains(x, y))
	{
		ret = true;

		Transform4x4f ti = trans;
		ti.translate(0, -mCameraOffset);

		float ry = 0;
		float rowHeight = getRowHeight();
		Vector2f itemSize(getSize().x(), rowHeight);

		for (unsigned int i = 0; i < mEntries.size(); i++)
		{

			if (ry - mCameraOffset + rowHeight >= 0)
			{
				rect = Renderer::getScreenRect(ti, itemSize, true);
				if (rect.contains(x, y))
				{
					mHotRow = i;
					break;
				}
			}

			ti.translate(0, rowHeight);
			ry += rowHeight;
			if (ry - mCameraOffset > mSize.y())
				break;
		}

		if (pResult != nullptr)
			pResult->push_back(this);

		trans.translate(0, -mCameraOffset);

		for (int i = 0; i < (int)getChildCount(); i++)
			ret |= getChild(i)->hitTest(x, y, trans, pResult);
	}

	return ret;
}

template <typename T>
// A left click selects a row or starts a drag; releasing without dragging
// activates the row through the regular input path.
bool TextListComponent<T>::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button == 1)
	{
		mTimeHoldingButton = -1;

		if (pressed)
		{
			if (mHotRow == mCursor)
				mPressedRow = mHotRow;
			else
				mPressedRow = -1;

			if (mHotRow >= 0)
			{
				float camOffset = mCameraOffset;
				mCursor = mHotRow;
				onCursorChanged(CURSOR_STOPPED);
				mCameraOffset = camOffset;

				mTimeHoldingButton = 0;
			}

			mPressedPoint = Vector2i(x, y);
			mWindow->setMouseCapture(this);
		}
		else if (mWindow->hasMouseCapture(this))
		{
			mWindow->releaseMouseCapture();

			auto row = mPressedRow;
			mPressedRow = -1;
			mPressedPoint = Vector2i(-1, -1);
			mTimeHoldingButton = -1;

			if (row == mHotRow && mCursor == row)
				InputManager::getInstance()->sendMouseClick(mWindow, 1);
		}

		return true;
	}

	return false;
}

template <typename T>
// Dragging scrolls the list by the vertical distance since the last event.
void TextListComponent<T>::onMouseMove(int x, int y)
{
	if (mPressedPoint.x() != -1 && mPressedPoint.y() != -1 && mWindow->hasMouseCapture(this))
	{
		mTimeHoldingButton = -1;
		mHotRow = -1;

		float yOffset = getRowHeight() * mEntries.size();
		yOffset -= getSize().y();
		if (yOffset <= 0)
			return;

		mCameraOffset += mPressedPoint.y() - y;

		if (mCameraOffset < 0)
			mCameraOffset = 0;

		if (mCameraOffset > yOffset)
			mCameraOffset = yOffset;

		mPressedPoint = Vector2i(x, y);
	}
}

template <typename T>
bool TextListComponent<T>::onMouseWheel(int delta)
{
	listInput(-delta);
	mScrollVelocity = 0;
	mTimeHoldingButton = -1;
	mHotRow = -1;
	return true;
}
