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

/// <summary>
/// Sort GuiComponents by binding expressions inter-dependancies
/// </summary>
void visit(const std::vector<GuiComponent*>& items, const std::string& itemId, std::vector<GuiComponent*>& sortedItems, std::unordered_map<GuiComponent*, bool>& visited)
{
	auto itemIt = std::find_if(items.begin(), items.end(), [&](GuiComponent* item)
	    { return !visited[item] && item->getTag() == itemId; });
	if (itemIt != items.end())
	{
		GuiComponent* comp = *itemIt;
		visited[comp] = true;

		for (const auto& expression : comp->getBindingExpressions())
		{
			for (const auto& name : Utils::String::extractStrings(expression.second, "{", ":"))
			{
				if (name == "system" || name == "game" || name == "collection" || name == "grid")
					continue;

				auto referenceIt = std::find_if(items.begin(), items.end(), [&](GuiComponent* item)
				    { return item->getTag() == name; });
				if (referenceIt != items.end())
				{
					visit(items, name, sortedItems, visited);
					break;
				}
			}
		}

		sortedItems.push_back(comp);
	}
}

bool GuiComponent::hasStoryBoard(const std::string& name, bool compareEmptyName)
{
	if (!name.empty() || compareEmptyName)
		return mStoryboardAnimator != nullptr && mStoryboardAnimator->getName() == name;

	return mStoryboardAnimator != nullptr;
}

bool GuiComponent::currentStoryBoardHasProperty(const std::string& propertyName)
{
	if (mStoryboardAnimator == nullptr)
		return false;

	return storyBoardExists(mStoryboardAnimator->getName(), propertyName);
}

bool GuiComponent::updatePendingStoryboards(int deltaTime, bool alreadyUpdated)
{
	bool running = false;
	if (mStoryboardAnimator && mStoryboardAnimator->hasPendingAnimations())
		running = alreadyUpdated || mStoryboardAnimator->update(deltaTime);

	for (auto child : mChildren)
		running |= child->updatePendingStoryboards(deltaTime, alreadyUpdated);

	return running;
}

bool GuiComponent::isStoryBoardRunning(const std::string& name)
{
	if (!name.empty())
		return mStoryboardAnimator != nullptr && mStoryboardAnimator->getName() == name && mStoryboardAnimator->isRunning();

	return mStoryboardAnimator != nullptr && mStoryboardAnimator->isRunning();
}

void GuiComponent::pauseStoryboard()
{
	if (mStoryboardAnimator)
		mStoryboardAnimator->pause();
}

void GuiComponent::deselectStoryboard(bool restoreinitialProperties)
{
	if (mStoryboardAnimator != nullptr)
	{
		if (!restoreinitialProperties)
			mStoryboardAnimator->clearInitialProperties();

		mStoryboardAnimator->stop();
		mStoryboardAnimator->reset();
		delete mStoryboardAnimator;
		mStoryboardAnimator = nullptr;
	}
}

void GuiComponent::enableStoryboardProperty(const std::string& name, bool enable)
{
	if (mStoryboardAnimator != nullptr)
		mStoryboardAnimator->enableProperty(name, enable);
}

void GuiComponent::updateBindings(IBindable* bindable)
{
	auto recursiveExtraChildrens = enumerateExtraChildrens();

	// Sort items by inter-dependency -> The ones that references another one are last
	std::vector<GuiComponent*> sortedItems;
	std::unordered_map<GuiComponent*, bool> visited;

	for (auto child : recursiveExtraChildrens)
		visit(recursiveExtraChildrens, child->getTag(), sortedItems, visited);

	bool hasStackPanel = false;

	for (auto child : sortedItems)   // recursiveExtraChildrens
	{
		hasStackPanel |= child->getThemeTypeName() == "stackpanel";
		BindingManager::updateBindings(child, bindable, false);
	}

	if (hasStackPanel)
	{
		for (auto child : recursiveExtraChildrens)
			if (child->getThemeTypeName() == "stackpanel")
				child->onSizeChanged();
	}
}
