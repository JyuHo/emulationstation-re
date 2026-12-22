#pragma once
#ifndef ES_CORE_COMPONENTS_IMAGE_GRID_GROUP_TEMPLATE_H
#define ES_CORE_COMPONENTS_IMAGE_GRID_GROUP_TEMPLATE_H

#include "ThemeData.h"

#include <memory>
#include <string>

class GuiComponent;
class Window;

// Group headers of a grouped image grid themed with <groupTemplate> (ImageGridGroupTemplate.cpp).
// The template is a control whose children bind to {group:name} and {group:count}.
namespace ImageGridGroupTemplate
{
	// The <groupTemplate> child of an <imagegrid> element, or nullptr
	const ThemeData::ThemeElement* find(const ThemeData::ThemeElement* grid);

	// A header built from the template, bound to the group's label and size
	std::shared_ptr<GuiComponent> create(Window* window, const ThemeData::ThemeElement* groupTemplate, const std::string& label, int count);
}   // namespace ImageGridGroupTemplate

#endif   // ES_CORE_COMPONENTS_IMAGE_GRID_GROUP_TEMPLATE_H
