#pragma once
#ifndef ES_CORE_COMPONENTS_RUST_COMPONENT_H
#define ES_CORE_COMPONENTS_RUST_COMPONENT_H

#include "GuiComponent.h"

// A component that is written in Rust (rust/es-utils/src/widget.rs), among those that are still in C++
class RustComponent : public GuiComponent
{
  public:
	using GuiComponent::GuiComponent;

	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
};

#endif   // ES_CORE_COMPONENTS_RUST_COMPONENT_H
