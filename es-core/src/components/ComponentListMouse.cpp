#include "components/ComponentList.h"
#include "Window.h"

#include "InputManager.h"
#include "es_rust_core_components_a.h"

// A left click selects the row under the pointer and captures the mouse so a
// drag can scroll the list. A release without dragging activates the row.
bool ComponentList::onMouseClick(int button, bool pressed, int x, int y)
{
	const EsComponentListMouse click = es_components_list_mouse(button, pressed, button == 1 && !pressed && mWindow->hasMouseCapture(this));
	if (click == ES_COMPONENT_LIST_MOUSE_IGNORED)
		return false;
	if (click == ES_COMPONENT_LIST_MOUSE_PRESS)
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
		return true;
	}
	if (click == ES_COMPONENT_LIST_MOUSE_RELEASE)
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
