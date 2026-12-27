#pragma once

#include "components/TextListComponent.h"

namespace TextListMouse
{
	struct Pointer
	{
		int x;
		int y;
		const Transform4x4f& trans;
	};

	inline bool isUnder(void* context, const float* area)
	{
		const Pointer& pointer = *static_cast<const Pointer*>(context);
		Transform4x4f trans = pointer.trans;
		trans.translate(area[0], area[1]);
		return Renderer::getScreenRect(trans, Vector2f(area[2], area[3]), true).contains(pointer.x, pointer.y);
	}
}   // namespace TextListMouse

template <typename T>
// Hit testing resolves the row under the pointer.
bool TextListComponent<T>::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	Transform4x4f trans = parentTransform * getTransform();

	es_text_list_point(state(), nullptr, nullptr);

	auto rect = Renderer::getScreenRect(trans, getSize(), true);
	if (x == -1 || y == -1 || !rect.contains(x, y))
		return false;

	TextListMouse::Pointer pointer = { x, y, trans };
	updateRows();
	es_text_list_point(state(), &pointer, TextListMouse::isUnder);

	if (pResult != nullptr)
		pResult->push_back(this);

	trans.translate(0, -es_text_list_camera(state()));

	for (int i = 0; i < (int)getChildCount(); i++)
		getChild(i)->hitTest(x, y, trans, pResult);

	return true;
}

template <typename T>
// A left click selects a row or starts a drag; releasing without dragging
// activates the row that was already selected through the regular input path.
bool TextListComponent<T>::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button != 1)
		return false;

	updateRows();
	if (pressed)
	{
		const int row = es_text_list_press(state(), y);
		if (row >= 0)
		{
			// the rows stay where they are
			const float camera = es_text_list_camera(state());
			mCursor = row;
			onCursorChanged(CURSOR_STOPPED);
			es_text_list_set_camera(state(), camera);
		}

		mWindow->setMouseCapture(this);
	}
	else if (mWindow->hasMouseCapture(this))
	{
		mWindow->releaseMouseCapture();

		if (es_text_list_release(state()))
			InputManager::getInstance()->sendMouseClick(mWindow, 1);
	}
	else
		es_text_list_stop_press(state());

	return true;
}

template <typename T>
// Dragging scrolls the list by the vertical distance since the last event.
void TextListComponent<T>::onMouseMove(int x, int y)
{
	if (!mWindow->hasMouseCapture(this))
		return;

	updateRows();
	es_text_list_drag(state(), y);
}

template <typename T>
bool TextListComponent<T>::onMouseWheel(int delta)
{
	listInput(-delta);
	mScroll.velocity = 0;
	es_text_list_stop_press(state());
	es_text_list_point(state(), nullptr, nullptr);
	return true;
}
