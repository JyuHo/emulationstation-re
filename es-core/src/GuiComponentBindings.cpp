#include "GuiComponent.h"

#include "BindingManager.h"
#include "es_rust.h"
#include "utils/RustText.h"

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
