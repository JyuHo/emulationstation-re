// Sorts the switches of a RomM page by their label.
#include "guis/GuiRommSettingsSwitches.h"

#include "es_rust_romm_pages.h"
#include "utils/RustTexts.h"

#include <vector>

namespace
{
	struct SortContext
	{
		const std::vector<RommSwitches::Item>* items;
		std::vector<RommSwitches::Item>* sorted;
	};
}   // namespace

void RommSwitches::sort(std::vector<Item>& items)
{
	std::vector<std::string> labels;
	labels.reserve(items.size());
	for (const auto& item : items)
		labels.push_back(item.label);
	const auto views = Utils::RustText::views(labels);

	std::vector<Item> sorted;
	sorted.reserve(items.size());
	SortContext context = { &items, &sorted };
	es_romm_switches_order({ views.data(), views.size() }, &context, [](void* out, size_t place)
	    {
		    auto& context = *static_cast<SortContext*>(out);
		    context.sorted->push_back((*context.items)[place]); });
	items = std::move(sorted);
}
