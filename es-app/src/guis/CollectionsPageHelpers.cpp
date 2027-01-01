// What the lists of the page of the collections ask to Rust: the settings of the grouped systems.
#include "guis/CollectionsPageHelpers.h"

#include "Settings.h"
#include "es_rust_collections_page.h"
#include "utils/RustTexts.h"

namespace CollectionsPage
{
	bool isUngrouped(EsText name)
	{
		std::string key;
		es_collections_ungroup_key(name, &key, Utils::RustText::append);
		return Settings::getInstance()->getBool(key);
	}

	bool isUngrouped(const std::string& name)
	{
		return isUngrouped(Utils::RustText::view(name));
	}

	void setUngrouped(EsText name, bool value)
	{
		std::string key;
		es_collections_ungroup_key(name, &key, Utils::RustText::append);
		Settings::getInstance()->setBool(key, value);
	}

	std::vector<std::string> sortedGroups(const std::unordered_set<std::string>& names)
	{
		std::vector<std::string> all(names.cbegin(), names.cend()), sorted;
		const auto views = Utils::RustText::views(all);
		es_collections_sorted_groups({ views.data(), views.size() }, &sorted, Utils::RustText::addItem);
		return sorted;
	}
}   // namespace CollectionsPage
