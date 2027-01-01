// The custom collections of the page, grouped and ordered by Rust.
#include "guis/CollectionsPageHelpers.h"

#include "es_rust_collections_page.h"

#include <vector>

namespace CollectionsPage
{
	void addCustomCollections(OptionListComponent<std::string>& list, const std::map<std::string, CollectionSystemData>& collections, std::vector<std::string>& names,
	    const std::string& editableLabel, const std::string& dynamicLabel)
	{
		std::vector<const CollectionSystemData*> items;
		std::vector<uint8_t> isDynamic;
		for (const auto& [name, collection] : collections)
		{
			items.push_back(&collection);
			isDynamic.push_back(collection.filteredIndex != nullptr ? 1 : 0);
		}
		std::vector<size_t> order;
		es_collections_custom_order(isDynamic.data(), isDynamic.size(), &order, [](void* out, size_t place)
		    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
		int group = -1;
		for (const size_t place : order)
		{
			const int kind = isDynamic[place] != 0 ? 1 : 0;
			if (kind != group)
			{
				list.addGroup(kind == 1 ? dynamicLabel : editableLabel);
				group = kind;
			}
			const CollectionSystemData* collection = items[place];
			list.add(collection->decl.longName, collection->decl.name, collection->isEnabled, false);
			names.push_back(collection->decl.name);
		}
	}
}   // namespace CollectionsPage
