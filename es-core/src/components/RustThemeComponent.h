#pragma once
#ifndef ES_CORE_COMPONENTS_RUST_THEME_COMPONENT_H
#define ES_CORE_COMPONENTS_RUST_THEME_COMPONENT_H

#include "components/RustComponent.h"
#include "renderers/Renderer.h"
#include "ThemeData.h"

#include <initializer_list>

// A component written in Rust that has properties of the themes, and can draw with a texture and a shader
class RustThemeComponent : public RustComponent
{
  public:
	using RustComponent::RustComponent;

	ThemeData::ThemeElement::Property getProperty(const std::string name) override;
	void setProperty(const std::string name, const ThemeData::ThemeElement::Property& value) override;

	// For what it draws with a texture, and with a shader if it has one
	virtual bool bindTexture(int /*number*/)
	{
		return false;
	}
	virtual void changeBehind(const Transform4x4f& /*place*/) {}
	virtual const Renderer::ShaderInfo& getShader() const
	{
		return mShader;
	}

  protected:
	// The properties that only this kind of component has: all of them, or some in their order
	void setFromTheme(const ThemeData::ThemeElement& element);
	void setFromTheme(const ThemeData::ThemeElement& element, std::initializer_list<const char*> names);
	void setShader(const std::string& path);
	void updateShader();

  private:
	Renderer::ShaderInfo mShader;
};

#endif   // ES_CORE_COMPONENTS_RUST_THEME_COMPONENT_H
