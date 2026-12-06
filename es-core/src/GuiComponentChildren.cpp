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

void GuiComponent::addChild(GuiComponent* cmp)
{
	mChildren.push_back(cmp);

	if (cmp->getParent())
		cmp->getParent()->removeChild(cmp);

	cmp->setParent(this);
	cmp->mShowing = mShowing;
}

void GuiComponent::removeChild(GuiComponent* cmp)
{
	if (!cmp->getParent())
		return;

	if (cmp->getParent() != this)
	{
		LOG(LogError) << "Tried to remove child from incorrect parent!";
	}

	cmp->setParent(nullptr);

	for (auto i = mChildren.cbegin(); i != mChildren.cend(); i++)
	{
		if (*i == cmp)
		{
			mChildren.erase(i);
			return;
		}
	}
}

void GuiComponent::clearChildren()
{
	mChildren.clear();
}

void GuiComponent::sortChildren()
{
	std::stable_sort(mChildren.begin(), mChildren.end(), [](GuiComponent* a, GuiComponent* b)
	    { return b->getZIndex() > a->getZIndex(); });
}

unsigned int GuiComponent::getChildCount() const
{
	return (int)mChildren.size();
}

GuiComponent* GuiComponent::getChild(unsigned int i) const
{
	return mChildren.at(i);
}

void GuiComponent::setParent(GuiComponent* parent)
{
	mParent = parent;

	if (mParent != nullptr)
	{
		mShowing = mParent->mShowing;

		setAmbientOpacity(mParent->getOpacity());
	}
}

GuiComponent* GuiComponent::getParent() const
{
	return mParent;
}

void GuiComponent::loadThemedChildren(const ThemeData::ThemeElement* elem)
{
	if (mChildren.size())
	{
		for (int i = (int)mChildren.size() - 1; i >= 0; i--)
		{
			auto child = getChild(i);
			if (child->mExtraType == ExtraType::EXTRACHILDREN)
				delete child;
		}
	}

	if (elem->children.size() == 0)
		return;

	for (const std::pair<std::string, ThemeData::ThemeElement>& child : elem->children)
	{
		if (child.second.type == "shader")
			continue;

		auto comp = ThemeData::createExtraComponent(mWindow, child.second, false);
		if (comp != nullptr)
		{
			comp->setTag(child.first);
			comp->setExtraType(ExtraType::EXTRACHILDREN);

			std::pair<std::string, ThemeData::ThemeElement>* item = (std::pair<std::string, ThemeData::ThemeElement>*)&child;

			// Default pos & size properties
			if (child.second.properties.find("pos") == child.second.properties.cend() &&
			    child.second.properties.find("x") == child.second.properties.cend() &&
			    child.second.properties.find("y") == child.second.properties.cend())
				item->second.properties["pos"] = Vector2f(0, 0);

			if (child.second.properties.find("size") == child.second.properties.cend() &&
			    child.second.properties.find("minSize") == child.second.properties.cend() &&
			    child.second.properties.find("maxSize") == child.second.properties.cend() &&
			    child.second.properties.find("w") == child.second.properties.cend() &&
			    child.second.properties.find("w") == child.second.properties.cend() &&
			    child.second.properties.find("h") == child.second.properties.cend())
				item->second.properties["size"] = Vector2f(1, 1);

			addChild(comp);
			ThemeData::applySelfTheme(comp, child.second);
		}
	}

	sortChildren();
}

std::vector<GuiComponent*> GuiComponent::enumerateExtraChildrens()
{
	std::vector<GuiComponent*> recursiveExtraChildrens;

	std::stack<GuiComponent*> stack;
	stack.push(this);

	while (stack.size())
	{
		GuiComponent* current = stack.top();
		stack.pop();

		for (auto it : current->mChildren)
		{
			if (!it->mVisible)
				continue;

			stack.push(it);

			if (it->mExtraType == ExtraType::EXTRACHILDREN)
				recursiveExtraChildrens.push_back(it);
			else if (it->getBindingExpressions().size())
				recursiveExtraChildrens.push_back(it);
		}
	}

	return recursiveExtraChildrens;
}
