// The system where ES starts, in the page of the collections. Rust describes the other options:
// rust/es-utils/src/settings_page/collections.rs
#include "guis/GuiCollectionSystemsOptions.h"

#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "components/OptionListComponent.h"

#include <string>

// It only affects the next start. The systems are in groups if the view of the systems has them
void GuiCollectionSystemsOptions::addStartSystem()
{
	std::string startupSystem = Settings::getInstance()->getString("StartupSystem");

	auto systemfocus_list = std::make_shared<OptionListComponent<std::string>>(mWindow, _("START ON SYSTEM"), false);
	systemfocus_list->add(_("NONE"), "", startupSystem == "");
	systemfocus_list->add(_("RESTORE LAST SELECTED"), "lastsystem", startupSystem == "lastsystem");

	if (SystemData::IsManufacturerSupported && (Settings::getInstance()->getString("SortSystems") == "manufacturer" || Settings::getInstance()->getString("SortSystems") == "subgroup"))
	{
		std::string man;
		for (auto system : SystemData::sSystemVector)
		{
			if (!system->isVisible())
				continue;

			if (man != system->getSystemMetadata().manufacturer)
			{
				systemfocus_list->addGroup(system->getSystemMetadata().manufacturer);
				man = system->getSystemMetadata().manufacturer;
			}

			systemfocus_list->add(system->getName(), system->getName(), startupSystem == system->getName());
		}
	}
	else
	{
		for (auto system : SystemData::sSystemVector)
			if (system->isVisible())
				systemfocus_list->add(system->getName(), system->getName(), startupSystem == system->getName());
	}

	if (!systemfocus_list->hasSelection())
		systemfocus_list->selectFirstItem();

	addWithLabel(_("START ON SYSTEM"), systemfocus_list);
	addSaveFunc([systemfocus_list]
	    { 
		Settings::getInstance()->setString("StartupSystem", systemfocus_list->getSelected()); 
		Settings::getInstance()->setString("LastSystem", ""); });
}
