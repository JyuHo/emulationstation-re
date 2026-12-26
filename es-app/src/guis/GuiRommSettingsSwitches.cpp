#include "guis/GuiRommSettingsSwitches.h"

#include "components/SwitchComponent.h"
#include "guis/GuiSettings.h"
#include "utils/StringUtil.h"

#include <algorithm>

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

void RommSwitches::sort(std::vector<Item>& items)
{
	std::ranges::sort(items, {}, [](const Item& item)
	    { return Utils::String::toLower(item.label); });
}

std::set<std::string> RommSwitches::withState(std::set<std::string> keys, const States& states, bool state)
{
	for (const auto& [key, isOn] : states)
		if (isOn == state)
			keys.insert(key);
		else
			keys.erase(key);
	return keys;
}
