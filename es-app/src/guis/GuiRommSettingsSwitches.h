#pragma once
#ifndef ES_APP_GUIS_GUI_ROMM_SETTINGS_SWITCHES_H
#define ES_APP_GUIS_GUI_ROMM_SETTINGS_SWITCHES_H

#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

class Window;

// The pages of RomM that are a list of switches: the systems, the collections and the medias
namespace RommSwitches
{
	struct Item
	{
		std::string key;
		std::string label;
		std::string description;
		bool isOn;
	};
	using States = std::vector<std::pair<std::string, bool>>;   // by key

	void open(Window* window, const std::string& title, const std::vector<Item>& items, const std::function<void(const States&)>& onClose);
	void sort(std::vector<Item>& items);   // by label

	// The keys with this state are added to the others, that the page may not have shown
	std::set<std::string> withState(std::set<std::string> keys, const States& states, bool state);
}   // namespace RommSwitches

#endif   // ES_APP_GUIS_GUI_ROMM_SETTINGS_SWITCHES_H
