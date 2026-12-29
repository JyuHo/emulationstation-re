#include "guis/GuiRommSettingsSwitches.h"

#include "components/SwitchComponent.h"
#include "guis/GuiSettings.h"

void RommSwitches::open(Window* window, const std::string& title, const std::vector<Item>& items, const std::function<void(const States&)>& onClose)
{
	auto page = new GuiSettings(window, title);
	std::vector<std::pair<std::string, std::shared_ptr<SwitchComponent>>> switches;
	for (const auto& item : items)
	{
		auto component = std::make_shared<SwitchComponent>(window, item.isOn);
		page->addWithDescription(item.label, item.description, component);
		switches.emplace_back(item.key, component);
	}

	page->addSaveFunc([switches, onClose]
	    {
		States states;
		for (const auto& [key, component] : switches)
			states.emplace_back(key, component->getState());
		onClose(states); });
	window->pushGui(page);
}
