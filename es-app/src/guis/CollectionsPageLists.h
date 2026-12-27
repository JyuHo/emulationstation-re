#pragma once
#ifndef ES_APP_GUIS_COLLECTIONS_PAGE_LISTS_H
#define ES_APP_GUIS_COLLECTIONS_PAGE_LISTS_H

#include "Settings.h"
#include "SystemData.h"
#include "components/OptionListComponent.h"
#include "es_rust_collections_page.h"
#include "utils/RustTexts.h"

#include <string>
#include <vector>

// What the lists of the page of the collections share
namespace CollectionsPage
{
	// Adds the systems to a list, in groups if the view of the systems has them
	template <typename T, typename Add>
	void addSystems(OptionListComponent<T>& list, const std::vector<SystemData*>& systems, const Add& add)
	{
		const std::string order = Settings::getInstance()->getString("SortSystems");
		const bool isByMaker = es_systems_are_by_maker(Utils::RustText::view(order), SystemData::IsManufacturerSupported);
		std::string maker;
		for (SystemData* system : systems)
		{
			const std::string& own = system->getSystemMetadata().manufacturer;
			if (isByMaker && own != maker)
				list.addGroup(own);
			maker = own;
			add(system);
		}
	}

	// Writes a setting that is a list of names. It keeps the ones that the page does not list. True if it changes
	inline bool save(const std::string& setting, char separator, const std::vector<std::string>& listed, const std::vector<std::string>& chosen)
	{
		using namespace Utils::RustText;
		const std::string old = Settings::getInstance()->getString(setting);
		const auto listedNames = views(listed), chosenNames = views(chosen);
		std::string names;
		return es_names_after(view(old), separator, { listedNames.data(), listedNames.size() }, { chosenNames.data(), chosenNames.size() }, &names, append) &&
		    Settings::getInstance()->setString(setting, names);
	}
}   // namespace CollectionsPage

#endif   // ES_APP_GUIS_COLLECTIONS_PAGE_LISTS_H
