// Compares the tree of the components in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldComponentTree.h"

#include "ComponentChildren.h"
#include "ComponentState.h"

#include <array>
#include <cstdio>
#include <random>
#include <string>

// The C++ object of a component
class GuiComponent
{
  public:
	OldComponentTree::Component old;
	ComponentState state{ this };
	const ComponentChildren children{ state.get() };
};

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void same(const GuiComponent& component, const std::string& what)
	{
		const auto& old = component.old;
		const EsComponent& now = *component.state.get();
		check((old.mParent == nullptr) == (now.parent == nullptr), what + ": parent or not");
		check(old.mParent == nullptr || now.parent == nullptr || old.mParent == &static_cast<GuiComponent*>(now.parent->owner)->old, what + ": parent");
		check(old.mShowing == now.isShowing && old.mChildZIndexDirty == now.isToSort && old.mZIndex == now.place.zIndex, what + ": signs");
		check(old.mChildren.size() == component.children.size() && old.mChildren.empty() == component.children.empty(), what + ": number of children");
		size_t i = 0;
		for (GuiComponent* child : component.children)
		{
			check(i < old.mChildren.size() && old.mChildren[i] == &child->old && component.children.at(i) == child, what + ": child " + std::to_string(i));
			++i;
		}
		check(i == component.children.size(), what + ": end of the loop");
	}

	std::string change(GuiComponent& one, GuiComponent& other)
	{
		EsComponent* node = one.state.get();
		EsComponent* child = other.state.get();
		switch (below(9))
		{
		case 0:
		case 1:
		case 2:
			one.old.addChild(&other.old);
			es_component_add_child(node, child);
			return "add";
		case 3:
		{
			const int errors = one.old.errors;
			one.old.removeChild(&other.old);
			check(es_component_remove_child(node, child) == (errors == one.old.errors), "the child of another one");
			return "remove";
		}
		case 4:
		{
			static const float KNOWN[] = { 0.0f, -0.0f, 1.0f, -5.0f, 40.0f, 40.5f };
			const float index = KNOWN[below(std::size(KNOWN))];
			one.old.setZIndex(index);
			es_component_set_z_index(node, index);
			return "z index";
		}
		case 5:
			one.old.sortChildren();
			one.old.mChildZIndexDirty = false;
			es_component_sort_children(node);
			node->isToSort = false;
			return "sort";
		case 6:
			one.old.mShowing = node->isShowing = below(2) == 0;
			return "show";
		case 7:
		{
			GuiComponent* parent = below(2) == 0 ? &other : nullptr;
			one.old.setParent(parent != nullptr ? &parent->old : nullptr);
			es_component_set_parent(node, parent != nullptr ? child : nullptr);
			return "set the parent";
		}
		default:
			if (below(4) == 0)
			{
				one.old.clearChildren();
				es_component_clear_children(node);
			}
			return "clear";
		}
	}

	void tree()
	{
		std::array<GuiComponent, 7> components;
		for (int i = 0; i < 60; ++i)
		{
			const size_t one = below(components.size());
			const size_t other = (one + 1 + below(components.size() - 1)) % components.size();
			const std::string what = change(components[one], components[other]);
			for (GuiComponent& component : components)
			{
				same(component, what);
				check(components[one].old.isChild(&component.old) == es_component_has_child(components[one].state.get(), component.state.get()), what + ": is a child");
			}
		}
	}

	// Those of the same level keep their order. Only a long list shows it
	void sorting()
	{
		std::array<GuiComponent, 80> components;
		for (size_t i = 1; i < components.size(); ++i)
		{
			const auto index = static_cast<float>(below(4));
			components[0].old.addChild(&components[i].old);
			es_component_add_child(components[0].state.get(), components[i].state.get());
			components[i].old.setZIndex(index);
			es_component_set_z_index(components[i].state.get(), index);
		}
		components[0].old.sortChildren();
		es_component_sort_children(components[0].state.get());
		same(components[0], "a long list");
	}

	// A child that leaves during a loop: the next one is left out, as before, and nothing is read after the end
	void leaving()
	{
		std::array<GuiComponent, 5> components;
		EsComponent* parent = components[0].state.get();
		for (size_t i = 1; i < components.size(); ++i)
			es_component_add_child(parent, components[i].state.get());

		std::string seen;
		for (GuiComponent* child : components[0].children)
		{
			seen += static_cast<char>('0' + (child - components.data()));
			if (child == &components[1] || child == &components[4])
				es_component_remove_child(parent, child->state.get());
		}
		check(seen == "134", "leaving during a loop: " + seen);
		check(components[0].children.size() == 2, "what is left");

		bool isOut = false;
		try
		{
			components[0].children.at(2);
		}
		catch (const std::out_of_range&)
		{
			isOut = true;
		}
		check(isOut, "a child that is not there");
	}
}   // namespace

int main()
{
	leaving();
	for (int i = 0; i < 200; ++i)
		sorting();
	for (int i = 0; i < 20000; ++i)
		tree();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
