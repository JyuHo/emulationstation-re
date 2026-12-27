// Display options of the collections page: which systems are visible, and which systems of a group
// are merged into it. Both lists write their setting from the save callbacks registered here.
#include "guis/GuiCollectionSystemsOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "components/OptionListComponent.h"
#include "guis/CollectionsPageNames.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <string>
#include <vector>

void GuiCollectionSystemsOptions::addSystemsDisplayed()
{
	// SYSTEMS DISPLAYED
	auto hiddenSystems = Utils::String::split(Settings::getInstance()->getString("HiddenSystems"), ';');
	auto displayedSystems = std::make_shared<OptionListComponent<SystemData*>>(mWindow, _("SYSTEMS DISPLAYED"), true);

	if (SystemData::IsManufacturerSupported && (Settings::getInstance()->getString("SortSystems") == "manufacturer" || Settings::getInstance()->getString("SortSystems") == "subgroup"))
	{
		std::string man;
		for (auto system : SystemData::sSystemVector)
		{
			if (system->isCollection() /* || system->isGroupChildSystem()*/)
				continue;

			if (man != system->getSystemMetadata().manufacturer)
			{
				displayedSystems->addGroup(system->getSystemMetadata().manufacturer);
				man = system->getSystemMetadata().manufacturer;
			}

			displayedSystems->add(system->getFullName(), system, std::find(hiddenSystems.cbegin(), hiddenSystems.cend(), system->getName()) == hiddenSystems.cend(), false);
		}
	}
	else
	{
		for (auto system : SystemData::sSystemVector)
			if (!system->isCollection() /* && !system->isGroupChildSystem()*/)
				displayedSystems->add(system->getFullName(), system, std::find(hiddenSystems.cbegin(), hiddenSystems.cend(), system->getName()) == hiddenSystems.cend(), false);
	}

	addWithLabel(_("SYSTEMS DISPLAYED"), displayedSystems);
	addSaveFunc([this, displayedSystems]
	    {
		std::vector<SystemData*> sys = displayedSystems->getSelectedObjects();
		std::vector<std::string> names;
		std::vector<std::string> hiddenSystems;

		for (auto system : SystemData::sSystemVector)
		{
			if (system->isCollection() /* || system->isGroupChildSystem()*/)
				continue;

			names.push_back(system->getName());
			if (std::find(sys.cbegin(), sys.cend(), system) == sys.cend())
				hiddenSystems.push_back(system->getName());
		}

		if (saveCollectionsPageNames("HiddenSystems", ';', names, hiddenSystems))
		{
			Settings::getInstance()->saveFile();
			setVariable("reloadSystems", true);
		} });
}

void GuiCollectionSystemsOptions::addGroupedSystems()
{
	// GROUPED SYSTEMS
	std::vector<std::string> groupNames;
	for (const auto& systemName : SystemData::getAllGroupNames())
		groupNames.push_back(systemName);

	if (groupNames.size() > 0)
	{
		std::sort(groupNames.begin(), groupNames.end());

		std::vector<std::string> listed;   // a group of one system may not be shown
		auto ungroupedSystems = std::make_shared<OptionListComponent<std::string>>(mWindow, _("GROUPED SYSTEMS"), true);
		for (auto groupName : groupNames)
		{
			std::vector<std::string> systemNames;
			for (const auto& systemName : SystemData::getGroupChildSystemNames(groupName))
				systemNames.push_back(systemName);

			std::sort(systemNames.begin(), systemNames.end());

			// Don't group if system count is only 1 ?
			if (Settings::getInstance()->HideUniqueGroups())
			{
				int count = std::count_if(systemNames.cbegin(), systemNames.cend(), [&groupName](const std::string& name)
				    { return name != groupName; });
				if (count == 1)
				{
					auto groupSys = SystemData::getSystem(groupName);
					if (groupSys == nullptr)
						continue;
				}
			}

			SystemData* pSystem = SystemData::getSystem(groupName);
			if (pSystem != nullptr)
				ungroupedSystems->addGroup(Utils::String::toUpper(pSystem->getFullName()));
			else
				ungroupedSystems->addGroup(Utils::String::toUpper(groupName));

			for (const auto& systemName : systemNames)
			{
				if (systemName == groupName)
					continue;

				bool isChecked = !Settings::getInstance()->getBool(groupName + ".ungroup") && !Settings::getInstance()->getBool(systemName + ".ungroup");

				SystemData* pSystem = SystemData::getSystem(systemName);
				if (pSystem != nullptr)
					ungroupedSystems->add(pSystem->getFullName(), systemName, isChecked, false);
				else
					ungroupedSystems->add(systemName, systemName, isChecked, false);
				listed.push_back(systemName);
			}
		}

		if (listed.empty())
			return;

		addWithLabel(_("GROUPED SYSTEMS"), ungroupedSystems);

		addSaveFunc([this, ungroupedSystems, groupNames, listed]
		    {
			std::vector<std::string> checkedItems = ungroupedSystems->getSelectedObjects();

			for (const auto& groupName : groupNames)
			{
				if (std::find(checkedItems.cbegin(), checkedItems.cend(), groupName) == checkedItems.cend() && Settings::getInstance()->getBool(groupName + ".ungroup"))
					Settings::getInstance()->setBool(groupName + ".ungroup", false);

				for (const auto& systemName : SystemData::getGroupChildSystemNames(groupName))
				{
					if (std::find(listed.cbegin(), listed.cend(), systemName) == listed.cend())
						continue;

					bool unGrouped = std::find(checkedItems.cbegin(), checkedItems.cend(), systemName) == checkedItems.cend();

					if (Settings::getInstance()->getBool(systemName + ".ungroup") == unGrouped)
						continue;

					Settings::getInstance()->setBool(systemName + ".ungroup", unGrouped);
					setVariable("reloadSystems", true);
				}
			} });
	}
}
