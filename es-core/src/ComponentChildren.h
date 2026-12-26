#pragma once
#ifndef ES_CORE_COMPONENT_CHILDREN_H
#define ES_CORE_COMPONENT_CHILDREN_H

#include "es_rust_component.h"

#include <iterator>
#include <stdexcept>

class GuiComponent;

// The children of a GuiComponent, that Rust keeps in their order (rust/es-ffi/src/component_tree.rs). A loop can add
// or remove some: it goes on with the number that follows, and stops at the last one there is.
class ComponentChildren
{
  public:
	explicit ComponentChildren(const EsComponent* component)
	    : mComponent(component) {}

	size_t size() const
	{
		return mComponent->childCount;
	}
	bool empty() const
	{
		return size() == 0;
	}

	GuiComponent* at(size_t index) const
	{
		if (index >= size())
			throw std::out_of_range("ComponentChildren::at");
		return static_cast<GuiComponent*>(mComponent->children[index]->owner);
	}

	class Iterator
	{
	  public:
		explicit Iterator(const ComponentChildren& children)
		    : mChildren(children) {}

		GuiComponent* operator*() const
		{
			return mChildren.at(mIndex);
		}
		Iterator& operator++()
		{
			++mIndex;
			return *this;
		}
		bool operator==(std::default_sentinel_t) const
		{
			return mIndex >= mChildren.size();
		}

	  private:
		const ComponentChildren& mChildren;
		size_t mIndex = 0;
	};

	Iterator begin() const
	{
		return Iterator(*this);
	}
	std::default_sentinel_t end() const
	{
		return {};
	}

  private:
	const EsComponent* mComponent;
};

#endif   // ES_CORE_COMPONENT_CHILDREN_H
