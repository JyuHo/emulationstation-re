#pragma once
#ifndef ES_APP_VIEWS_SYSTEM_VIEW_DRAWN_EXTRAS_H
#define ES_APP_VIEWS_SYSTEM_VIEW_DRAWN_EXTRAS_H

#include "es_rust_systems.h"

#include <string>
#include <vector>

class GuiComponent;

// The extras of a system, as Rust sees them. What they show only matters during a fade
class DrawnExtras
{
  public:
	DrawnExtras(const std::vector<GuiComponent*>& extras, bool isFade);

	EsExtras view() const
	{
		return { mItems.data(), mItems.size() };
	}

  private:
	std::vector<std::string> mValues;
	std::vector<EsExtra> mItems;
};

#endif   // ES_APP_VIEWS_SYSTEM_VIEW_DRAWN_EXTRAS_H
