#pragma once

#ifndef ES_CORE_COMPONENTS_SCROLLBAR_COMPONENT_H
#define ES_CORE_COMPONENTS_SCROLLBAR_COMPONENT_H

#include "components/RustComponent.h"

// The bar of a list, for the classes that are still in C++. It is written in Rust: rust/es-utils/src/scrollbar.rs
class ScrollbarComponent : public RustComponent
{
  public:
	explicit ScrollbarComponent(Window* window);

	bool isEnabled() const;

	void setContainerBounds(const Vector3f& position, const Vector2f& size, bool vertical = true);
	void setRange(float min, float max, float pageSize);
	void setScrollPosition(float position);
	void onCursorChanged();

	void setColor(unsigned int color) override;

	void loadFromMenuTheme();
	void fromTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, const std::string& containerType);
};

#endif   // ES_CORE_COMPONENTS_SCROLLBAR_COMPONENT_H
