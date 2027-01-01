#pragma once
#ifndef ES_CORE_THEME_SUBSET_VIEWS_H
#define ES_CORE_THEME_SUBSET_VIEWS_H

// Keeps the texts of the subset objects alive while the subset rules read them from Rust.
// Only the name of a subset, the name of its value and the views it applies to are needed.

#include "ThemeData.h"
#include "es_rust_theme_subset.h"
#include "utils/RustText.h"

#include <cstddef>
#include <string>
#include <vector>

namespace ThemeSubsetViews
{
	struct Views
	{
		std::vector<EsText> appliesTo;
		std::vector<EsThemeSubsetInput> items;

		explicit Views(const std::vector<Subset>& subsets)
		{
			size_t total = 0;
			for (const auto& subset : subsets)
				total += subset.appliesTo.size();

			// Reserve first so that the pointers into appliesTo stay valid.
			appliesTo.reserve(total);
			items.reserve(subsets.size());
			for (const auto& subset : subsets)
			{
				const size_t first = appliesTo.size();
				for (const auto& view : subset.appliesTo)
					appliesTo.push_back(Utils::RustText::view(view));

				const EsTexts views{ subset.appliesTo.empty() ? nullptr : appliesTo.data() + first, subset.appliesTo.size() };
				items.push_back({ Utils::RustText::view(subset.subset), Utils::RustText::view(subset.name), views });
			}
		}

		EsThemeSubsets list() const
		{
			return { items.data(), items.size() };
		}
	};
}   // namespace ThemeSubsetViews

#endif   // ES_CORE_THEME_SUBSET_VIEWS_H
