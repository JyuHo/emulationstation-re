#pragma once
#ifndef ES_CORE_COMPONENTS_PROPERTY_HELPERS_H
#define ES_CORE_COMPONENTS_PROPERTY_HELPERS_H

#include "math/Vector2f.h"
#include "renderers/Renderer.h"

#include <string>

class GuiComponent;

// The scale that the size properties of a component are relative to: its parent, or the screen.
Vector2f propertyScaleOf(const GuiComponent* component);

// A size as a part of its scale.
Vector2f relativePropertySize(const Vector2f& size, const Vector2f& scale);

// The value of the shader parameter named by a property, or 0 when the shader has none.
float shaderPropertyValue(const Renderer::ShaderInfo& shader, const std::string& name);

// Updates an existing shader parameter from a theme value.
void setShaderPropertyValue(Renderer::ShaderInfo& shader, const std::string& name, double value);

#endif   // ES_CORE_COMPONENTS_PROPERTY_HELPERS_H
