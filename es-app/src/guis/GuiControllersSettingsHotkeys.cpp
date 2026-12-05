#include "GuiControllersSettings.h"
#include "GuiControllersSettingsHotkeys.h"

#include "ApiSystem.h"
#include "components/OptionListComponent.h"
#include "LocaleES.h"

void GuiControllersSettings::openControllersHotkeys()
{
	GuiSettings* s = new GuiSettings(mWindow, _("JOYSTICKS HOTKEYS"));

	auto keys_labels = getHotkeyInputDefinitions();
	auto targets_labels = getHotkeyTargetDefinitions();

	std::vector<Hotkey> hotkeys = ApiSystem::getInstance()->getJoysticksHotkeys();
	std::vector<std::string> hotkeys_values = ApiSystem::getInstance()->getJoysticksHotkeysValues();
	std::vector<std::shared_ptr<OptionListComponent<std::string>>> btns_elts;

	for (unsigned int i = 0; i < hotkeys.size(); i++)
	{
		// find the label
		std::string label = _("HOTKEY") + " + " + hotkeys[i].button;
		for (unsigned int x = 0; x < keys_labels.size(); x++)
		{
			if (keys_labels[x].code == hotkeys[i].button)
			{
				label = _("HOTKEY") + " + " + keys_labels[x].name;
				break;
			}
		}

		auto btn = std::make_shared<OptionListComponent<std::string>>(mWindow, label, false);

		// build the default label
		std::string default_label = hotkeys[i].default_action;
		for (unsigned int x = 0; x < targets_labels.size(); x++)
		{
			if (targets_labels[x].code == hotkeys[i].default_action)
			{
				default_label = targets_labels[x].name;
				break;
			}
		}

		if (hotkeys[i].default_action == "")
			default_label = _("NONE");

		btn->add(_("DEFAULT") + " (" + default_label + ")", "default", hotkeys[i].default_action == hotkeys[i].action);
		btn->add(_("NONE"), "none", hotkeys[i].default_action != "" && hotkeys[i].action == "");

		// add known hotkeys
		for (unsigned int v = 0; v < hotkeys_values.size(); v++)
		{
			// find the label
			std::string xlabel = hotkeys_values[v];
			for (unsigned int x = 0; x < targets_labels.size(); x++)
			{
				if (targets_labels[x].code == hotkeys_values[v])
				{
					xlabel = targets_labels[x].name;
					break;
				}
			}
			btn->add(xlabel, hotkeys_values[v], hotkeys[i].action != "" && hotkeys[i].default_action != hotkeys[i].action && hotkeys[i].action == hotkeys_values[v]);
		}

		s->addWithLabel(label, btn);
		btns_elts.push_back(btn);
	}

	s->addSaveFunc([hotkeys, btns_elts]
	    {
		std::vector<Hotkey> vals;
		for (unsigned int h = 0; h < hotkeys.size(); h++)
		{
			Hotkey k;
			k.button = hotkeys[h].button;
			k.action = btns_elts[h]->getSelected();
			vals.push_back(k);
		}
		ApiSystem::getInstance()->setJoysticksHotkeys(vals); });

	mWindow->pushGui(s);
}
