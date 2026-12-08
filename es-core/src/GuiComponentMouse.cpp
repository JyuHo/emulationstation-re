// Mouse and action dispatch for GUI components.
//
// Hit testing walks the children in reverse draw order so the topmost
// component receives the event first. The remaining handlers are the default
// no-op implementations that interactive subclasses override.
#include "GuiComponent.h"

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
#include "anim/StoryboardAnimator.h"
#include "components/ScrollableContainer.h"
#include "math/Vector2i.h"
#include "Sound.h"
#include "utils/StringUtil.h"
#include "BindingManager.h"

bool GuiComponent::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	if (!isVisible())
	{
		if (mIsMouseOver)
		{
			onMouseLeave();
			mIsMouseOver = false;
		}

		return false;
	}

	bool ret = false;

	Transform4x4f trans = getTransform() * parentTransform;

	auto rect = Renderer::getScreenRect(trans, getSize(), true);
	if (x != -1 && y != -1 && rect.contains(x, y))
	{
		if (pResult)
			pResult->push_back(this);

		if (!mIsMouseOver)
		{
			mIsMouseOver = true;
			onMouseEnter();
		}

		onMouseMove(x, y);
		ret = true;
	}
	else if (mIsMouseOver)
	{
		onMouseLeave();
		mIsMouseOver = false;
	}

	for (int i = 0; i < (int)getChildCount(); i++)
		ret |= getChild(i)->hitTest(x, y, trans, pResult);

	return ret;
}

void GuiComponent::onMouseLeave()
{
}

void GuiComponent::onMouseEnter()
{
}

void GuiComponent::onMouseMove(int x, int y)
{
}

bool GuiComponent::onMouseWheel(int delta)
{
	return false;
}

bool GuiComponent::onAction(const std::string& action)
{
	if (action == "none")
		return true;

	if (getParent() != nullptr)
		return getParent()->onAction(action);

	return false;
}

bool GuiComponent::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button == 1 && !mClickAction.empty())
	{
		if (pressed)
		{
			mMousePressed = true;
			mWindow->setMouseCapture(this);
		}
		else if (mMousePressed)
		{
			mWindow->releaseMouseCapture();
			mMousePressed = false;

			if (mIsMouseOver)
				onAction(mClickAction);
		}

		return true;
	}

	return false;
}
