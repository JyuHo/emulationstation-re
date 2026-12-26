#pragma once
#ifndef ES_CORE_COMPONENT_STATE_H
#define ES_CORE_COMPONENT_STATE_H

#include "es_rust_component.h"

#include <memory>
#include <type_traits>

// The state of a GuiComponent, that Rust owns (rust/es-utils/src/component_state.rs). It never moves: the components
// have references to its fields.
class ComponentState
{
  public:
	explicit ComponentState(void* owner = nullptr)
	    : mState(es_component_new(owner)) {}

	EsComponent* operator->() const
	{
		return mState.get();
	}
	EsComponent* get() const
	{
		return mState.get();
	}

	// Numbers of the state, as the vector or the transform that is made of them
	template <typename T, size_t Count>
	T& at(float (&numbers)[Count]) const
	{
		static_assert(std::is_standard_layout_v<T> && sizeof(T) == sizeof(numbers) && alignof(T) == alignof(float));
		return reinterpret_cast<T&>(numbers);
	}

  private:
	struct Free
	{
		void operator()(EsComponent* state) const
		{
			es_component_free(state);
		}
	};

	std::unique_ptr<EsComponent, Free> mState;
};

#endif   // ES_CORE_COMPONENT_STATE_H
