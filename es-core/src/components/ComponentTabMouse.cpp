#include "components/ComponentTab.h"

#include "Window.h"
#include "es_rust_core_components_a.h"
#include "renderers/Renderer.h"

namespace
{
	struct Pointer
	{
		int x;
		int y;
		const Transform4x4f& trans;
		Renderer::Rect strip;   // on the screen
	};

	bool isUnder(void* context, const float* area)
	{
		const Pointer& pointer = *static_cast<const Pointer*>(context);
		Renderer::Rect rect = pointer.strip;
		rect.x = area[0] * pointer.trans.r0().x() + pointer.trans.translation().x();
		rect.w = area[2] * pointer.trans.r0().x();
		return rect.contains(pointer.x, pointer.y);
	}
}   // namespace

bool ComponentTab::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	Transform4x4f trans = parentTransform * getTransform();

	bool ret = false;

	es_strip_point(state(), nullptr, nullptr);

	auto rect = Renderer::getScreenRect(trans, getSize(), true);
	if (x != -1 && y != -1 && rect.contains(x, y))
	{
		ret = true;

		Pointer pointer = { x, y, trans, rect };
		updateTabs();
		es_strip_point(state(), &pointer, isUnder);

		if (pResult != nullptr)
			pResult->push_back(this);
	}

	trans.translate(-es_strip_camera(state()), 0);

	for (int i = 0; i < (int)getChildCount(); i++)
		ret |= getChild(i)->hitTest(x, y, trans, pResult);

	return ret;
}

bool ComponentTab::onMouseClick(int button, bool pressed, int x, int y)
{
	(void)x;
	switch (es_components_list_mouse(button, pressed, button == 1 && !pressed && mWindow->hasMouseCapture(this)))
	{
	case ES_COMPONENT_LIST_MOUSE_IGNORED:
		return false;
	case ES_COMPONENT_LIST_MOUSE_PRESS:
		updateTabs();
		{
			const int tab = es_strip_press(state(), y);
			if (tab >= 0)
			{
				// the tabs stay where they are
				const float camera = es_strip_camera(state());
				mCursor = tab;
				onCursorChanged(CURSOR_STOPPED);
				es_strip_set_camera(state(), camera);
			}
		}
		mWindow->setMouseCapture(this);
		return true;
	case ES_COMPONENT_LIST_MOUSE_RELEASE:
		mWindow->releaseMouseCapture();
		es_strip_point(state(), nullptr, nullptr);
		return true;
	case ES_COMPONENT_LIST_MOUSE_CONSUMED:
	default:
		return true;
	}
}
