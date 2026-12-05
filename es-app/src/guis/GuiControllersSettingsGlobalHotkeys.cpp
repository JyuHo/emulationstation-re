#include "GuiControllersSettings.h"
#include "GuiControllersSettingsHotkeys.h"

#include "ApiSystem.h"
#include "components/OptionListComponent.h"
#include "LocaleES.h"

void GuiControllersSettings::openGlobalHotkeys()
{
	GuiSettings* s = new GuiSettings(mWindow, _("GLOBAL HOTKEYS"));
	initializeGlobalHotkeys(mWindow, s);

	mWindow->pushGui(s);
}

void GuiControllersSettings::initializeGlobalHotkeys(Window* window, GuiSettings* s)
{
	std::vector<std::shared_ptr<OptionListComponent<std::string>>> elts;
	auto targets_labels = getHotkeyTargetDefinitions();

	s->save();   // save the current step to avoid loosing information, will do nothing the first time while there is no save function
	s->clear();
	s->addEntry(_("DECLARE A NEW GLOBAL HOTKEY"), false, [this, window, s]
	    { declareGlobalHotkey(window, s); });

	std::vector<GlobalHotkey> hotkeys = ApiSystem::getInstance()->getGlobalHotkeys();
	std::vector<std::string> global_hotkeys_values = ApiSystem::getInstance()->getGlobalHotkeysValues();
	std::string current_device = "";

	for (unsigned int i = 0; i < hotkeys.size(); i++)
	{
		if (current_device != hotkeys[i].device_fancy_name)
		{
			current_device = hotkeys[i].device_fancy_name;
			s->addGroup(current_device);
		}

		auto elt = std::make_shared<OptionListComponent<std::string>>(mWindow, hotkeys[i].key, false);
		s->addWithLabel(hotkeys[i].key, elt);
		elts.push_back(elt);

		elt->add(_("NONE"), "none", hotkeys[i].action == "");

		// add known hotkeys
		for (unsigned int v = 0; v < global_hotkeys_values.size(); v++)
		{
			// find the label
			std::string xlabel = global_hotkeys_values[v];
			for (unsigned int x = 0; x < targets_labels.size(); x++)
			{
				if (targets_labels[x].code == global_hotkeys_values[v])
				{
					xlabel = targets_labels[x].name;
					break;
				}
			}
			elt->add(xlabel, global_hotkeys_values[v], hotkeys[i].action == global_hotkeys_values[v]);
		}
	}

	// reset the save function
	s->clearSaveFuncs();
	s->addSaveFunc([hotkeys, elts]
	    {
		for (unsigned int h = 0; h < hotkeys.size(); h++)
		{
			if (elts[h]->getSelected() == "none") // save save time, we do cleaning of none values
				ApiSystem::getInstance()->removeGlobalHotkey(hotkeys[h].device_config, hotkeys[h].key);
			else if (elts[h]->changed())
				ApiSystem::getInstance()->setGlobalHotkey(hotkeys[h].device_config, hotkeys[h].key, elts[h]->getSelected());
		} });
}
