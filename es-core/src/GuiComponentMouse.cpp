// Mouse and action dispatch for GUI components.
//
// Hit testing walks the children in reverse draw order so the topmost
// component receives the event first. The remaining handlers are the default
// no-op implementations that interactive subclasses override.
#include "GuiComponent.h"
#include "es_rust_core_components_a.h"
#include "utils/RustText.h"

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
#include "components/ScrollableContainer.h"
#include "math/Vector2i.h"
#include "Sound.h"
#include "utils/StringUtil.h"
#include "BindingManager.h"

bool GuiComponent::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	if (!isVisible())
	{
		const EsComponentHover hover = es_components_hover(false, false, mIsMouseOver);
		if (hover.events & ES_COMPONENT_HOVER_LEAVE)
		{
			onMouseLeave();
			mIsMouseOver = false;
		}

		return false;
	}

	bool ret = false;

	Transform4x4f trans = getTransform() * parentTransform;

	auto rect = Renderer::getScreenRect(trans, getSize(), true);
	const bool contains = x != -1 && y != -1 && rect.contains(x, y);
	const EsComponentHover hover = es_components_hover(true, contains, mIsMouseOver);
	if (contains)
	{
		if (pResult)
			pResult->push_back(this);

		if (hover.events & ES_COMPONENT_HOVER_ENTER)
		{
			mIsMouseOver = true;
			onMouseEnter();
		}

		if (hover.events & ES_COMPONENT_HOVER_MOVE)
		{
			mIsMouseOver = true;
			onMouseMove(x, y);
		}

		ret = true;
	}
	else if (hover.events & ES_COMPONENT_HOVER_LEAVE)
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
	const EsComponentAction result = es_components_action(Utils::RustText::view(action), getParent() != nullptr);
	if (result == ES_COMPONENT_ACTION_HANDLED)
		return true;
	return result == ES_COMPONENT_ACTION_FORWARD ? getParent()->onAction(action) : false;
}

bool GuiComponent::onMouseClick(int button, bool pressed, int x, int y)
{
	const EsComponentClick click = es_components_click(button, !mClickAction.empty(), pressed, mMousePressed, mIsMouseOver);
	if (click == ES_COMPONENT_CLICK_IGNORED)
		return false;
	if (click == ES_COMPONENT_CLICK_CAPTURED)
	{
		mMousePressed = true;
		mWindow->setMouseCapture(this);
		return true;
	}
	if (click == ES_COMPONENT_CLICK_CONSUMED)
		return true;

	mWindow->releaseMouseCapture();
	mMousePressed = false;
	if (click == ES_COMPONENT_CLICK_RELEASED_AND_ACTED)
		onAction(mClickAction);
	return true;
}
