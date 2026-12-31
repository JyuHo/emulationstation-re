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

void GuiComponent::addChild(GuiComponent* cmp)
{
	es_component_add_child(mState.get(), cmp->mState.get());
	cmp->setAmbientOpacity(getOpacity());
}

void GuiComponent::removeChild(GuiComponent* cmp)
{
	if (!es_component_remove_child(mState.get(), cmp->mState.get()))
		LOG(LogError) << "Tried to remove child from incorrect parent!";
}

void GuiComponent::clearChildren()
{
	es_component_clear_children(mState.get());
}

void GuiComponent::sortChildren()
{
	es_component_sort_children(mState.get());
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
	es_component_set_parent(mState.get(), parent != nullptr ? parent->mState.get() : nullptr);

	if (parent != nullptr)
		setAmbientOpacity(parent->getOpacity());
}

GuiComponent* GuiComponent::getParent() const
{
	return mState->parent != nullptr ? static_cast<GuiComponent*>(mState->parent->owner) : nullptr;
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
		if (es_components_child_skipped(Utils::RustText::view(child.second.type)))
			continue;

		auto comp = ThemeData::createExtraComponent(mWindow, child.second, false);
		if (comp != nullptr)
		{
			comp->setTag(child.first);
			comp->setExtraType(ExtraType::EXTRACHILDREN);

			std::pair<std::string, ThemeData::ThemeElement>* item = (std::pair<std::string, ThemeData::ThemeElement>*)&child;

			// Default pos & size properties
			const auto& properties = child.second.properties;
			const uint8_t defaults = es_components_child_defaults(properties.find("pos") != properties.cend(),
			    properties.find("x") != properties.cend(), properties.find("y") != properties.cend(), properties.find("size") != properties.cend(),
			    properties.find("minSize") != properties.cend(), properties.find("maxSize") != properties.cend(),
			    properties.find("w") != properties.cend(), properties.find("h") != properties.cend());
			if (defaults & 1)
				item->second.properties["pos"] = Vector2f(0, 0);
			if (defaults & 2)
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
			const uint8_t visit = es_components_extra_child_visit(it->isVisible(), (uint32_t)it->getExtraType(), !it->getBindingExpressions().empty());
			if (!(visit & 1))
				continue;

			stack.push(it);

			if (visit & 2)
				recursiveExtraChildrens.push_back(it);
		}
	}

	return recursiveExtraChildrens;
}
