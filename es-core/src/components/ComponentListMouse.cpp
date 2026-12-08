#include "components/ComponentList.h"
#include "Window.h"

#include "InputManager.h"
#include "renderers/Renderer.h"

// A left click selects the row under the pointer and captures the mouse so a
// drag can scroll the list. A release without dragging activates the row.
bool ComponentList::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button == 1)
	{
		if (pressed)
		{
			if (mHotRow >= 0)
			{
				float camOffset = mCameraOffset;
				mCursor = mHotRow;
				onCursorChanged(CURSOR_STOPPED);
				mCameraOffset = camOffset;
				mPressedRow = mHotRow;
			}

			mIsDragging = false;
			mPressedPoint = Vector2i(x, y);
			mWindow->setMouseCapture(this);
		}
		else if (mWindow->hasMouseCapture(this))
		{
			mWindow->releaseMouseCapture();

			auto row = mPressedRow;
			mPressedRow = -1;
			mPressedPoint = Vector2i(-1, -1);

			auto dragging = mIsDragging;
			mIsDragging = false;

			if (!dragging && row == mHotRow && mCursor == row)
				InputManager::getInstance()->sendMouseClick(mWindow, 1);
		}

		return true;
	}

	return false;
}

// Dragging moves the camera by the vertical distance since the last event,
// clamped to the scrollable range.
