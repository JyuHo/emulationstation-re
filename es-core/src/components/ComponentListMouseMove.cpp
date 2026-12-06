#include "components/ComponentList.h"
#include "Window.h"

void ComponentList::onMouseMove(int x, int y)
{
	if (mPressedPoint.x() != -1 && mPressedPoint.y() != -1 && mWindow->hasMouseCapture(this))
	{
		mIsDragging = true;
		mHotRow = -1;

		float yOffset = 0;
		for (const auto& entry : mEntries)
			yOffset += getRowHeight(entry.data);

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
