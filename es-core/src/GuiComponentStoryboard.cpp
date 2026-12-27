#include "GuiComponent.h"
#include "es_rust.h"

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
#include "utils/RustText.h"
#include "BindingManager.h"

// The components that the expressions of others name go first
static std::vector<GuiComponent*> sortByBindings(const std::vector<GuiComponent*>& items)
{
	std::vector<std::string> names;
	std::vector<std::vector<EsText>> expressions(items.size());
	std::vector<EsNamedComponent> components;
	names.reserve(items.size());   // the texts of the components must not move
	components.reserve(items.size());
	for (size_t i = 0; i < items.size(); ++i)
	{
		for (const auto& expression : items[i]->getBindingExpressions())
			expressions[i].push_back(Utils::RustText::view(expression.second));
		names.push_back(items[i]->getTag());
		components.push_back({ Utils::RustText::view(names.back()), { expressions[i].data(), expressions[i].size() } });
	}

	std::vector<size_t> order(items.size());
	es_binding_order(components.data(), components.size(), order.data());

	std::vector<GuiComponent*> sorted;
	sorted.reserve(items.size());
	for (const size_t index : order)
		sorted.push_back(items[index]);
	return sorted;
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
	bool hasStackPanel = false;

	for (auto child : sortByBindings(recursiveExtraChildrens))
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
