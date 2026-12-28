#pragma once

#ifndef ES_CORE_COMPONENTS_RECTANGLE_COMPONENT_H
#define ES_CORE_COMPONENTS_RECTANGLE_COMPONENT_H

#include "components/RustThemeComponent.h"

class TextureResource;

// A rectangle of a theme, for the classes that are still in C++. It is written in Rust: rust/es-utils/src/rectangle.rs
class RectangleComponent : public RustThemeComponent
{
  public:
	explicit RectangleComponent(Window* window);

	std::string getThemeTypeName() override { return "rectangle"; }

	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;
	bool bindTexture(int number) override;

  private:
	std::shared_ptr<TextureResource> mWhiteTexture;
};

#endif   // ES_CORE_COMPONENTS_RECTANGLE_COMPONENT_H
