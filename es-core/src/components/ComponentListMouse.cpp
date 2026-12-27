#include "components/ComponentList.h"
#include "Window.h"

#include "InputManager.h"

// A left click selects the row under the pointer and captures the mouse so a
// drag can scroll the list. A release without dragging activates the row.
bool ComponentList::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button != 1)
		return false;

	if (pressed)
	{
		updateRows();
		const int row = es_strip_press(state(), y);
		if (row >= 0)
		{
			// the rows stay where they are
			const float camera = es_strip_camera(state());
			mCursor = row;
			onCursorChanged(CURSOR_STOPPED);
			es_strip_set_camera(state(), camera);
		}

		mWindow->setMouseCapture(this);
	}
	else if (mWindow->hasMouseCapture(this))
	{
		mWindow->releaseMouseCapture();

		updateRows();
		if (es_strip_release(state()))
			InputManager::getInstance()->sendMouseClick(mWindow, 1);
	}

	return true;
}

void ComponentList::onMouseMove(int x, int y)
{
	if (!mWindow->hasMouseCapture(this))
		return;

	updateRows();
	es_strip_drag(state(), y);
}
