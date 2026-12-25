#include "components/ComponentList.h"
#include "Window.h"

void ComponentList::onMouseMove(int x, int y)
{
	if (mPressedPoint.x() != -1 && mPressedPoint.y() != -1 && mWindow->hasMouseCapture(this))
	{
		mIsDragging = true;
		mHotRow = -1;

		if (!es_list_drag(&mCameraOffset, mPressedPoint.y() - y, getTotalRowHeight(), getSize().y()))
			return;

		mPressedPoint = Vector2i(x, y);
	}
}
