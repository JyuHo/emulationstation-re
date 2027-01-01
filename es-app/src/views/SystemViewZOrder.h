#pragma once
#ifndef ES_APP_VIEWS_SYSTEM_VIEW_Z_ORDER_H
#define ES_APP_VIEWS_SYSTEM_VIEW_Z_ORDER_H

#include "GuiComponent.h"
#include "es_rust_splash.h"

#include <vector>

// Sorts the components by their z-index, keeping their order when they are equal.
inline void sortByZIndex(std::vector<GuiComponent*>& components)
{
	const size_t count = components.size();
	std::vector<float> zIndexes(count);
	for (size_t i = 0; i < count; ++i)
		zIndexes[i] = components[i]->getZIndex();
	std::vector<size_t> order(count);
	es_splash_sort_extras(zIndexes.data(), count, order.data());
	std::vector<GuiComponent*> sorted(count);
	for (size_t i = 0; i < count; ++i)
		sorted[i] = components[order[i]];
	components.swap(sorted);
}

#endif   // ES_APP_VIEWS_SYSTEM_VIEW_Z_ORDER_H
