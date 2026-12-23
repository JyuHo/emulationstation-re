#include "ApiSystem.h"
#include "ApiSystemXml.h"
#include "Log.h"
#include "utils/StringUtil.h"

std::vector<Hotkey> ApiSystem::getJoysticksHotkeys()
{
	std::vector<Hotkey> hotkeys;

	LOG(LogDebug) << "ApiSystem::getJoysticksHotkeys";

	auto res = executeEnumerationScript("batocera-joysticks-hotkeys");

	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "hotkeys");

	for (const auto& hotkey : root.children("hotkey"))
	{
		Hotkey hk;

		if (hotkey.hasAttribute("button"))
			hk.button = hotkey.attribute("button");

		if (hotkey.hasAttribute("action"))
			hk.action = hotkey.attribute("action");

		if (hotkey.hasAttribute("default"))
			hk.default_action = hotkey.attribute("default");

		hotkeys.push_back(hk);
	}
	return hotkeys;
}

std::vector<std::string> ApiSystem::getJoysticksHotkeysValues()
{
	return executeEnumerationScript("batocera-joysticks-hotkeys --values");
}

std::vector<std::string> ApiSystem::getGlobalHotkeysValues()
{
	std::vector<std::string> hotkeys;

	LOG(LogDebug) << "ApiSystem::getGlobalHotkeysValues";

	auto res = executeEnumerationScript("batocera-hotkeys --values");

	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "mapping");

	for (const auto& key : root.children("key"))
	{

		if (key.hasAttribute("name"))
		{
			std::string key_name = key.attribute("name");
			hotkeys.push_back(key_name);
		}
	}

	return hotkeys;
}

void ApiSystem::setJoysticksHotkeys(const std::vector<Hotkey>& hotkeys)
{
	LOG(LogDebug) << "ApiSystem::setJoysticksHotkeys";

	std::string params;
	for (unsigned int h = 0; h < hotkeys.size(); h++)
	{
		// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
		params = params + " --" + hotkeys[h].button + " " + hotkeys[h].action;
	}
	executeScript("batocera-joysticks-hotkeys " + params);
}

std::vector<GlobalHotkey> ApiSystem::detectGlobalHotkeys()
{
	std::vector<GlobalHotkey> hotkeys;

	LOG(LogDebug) << "ApiSystem::detectGlobalHotkey";

	auto res = executeEnumerationScript("batocera-hotkeys --detect");

	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "keys");

	for (const auto& key : root.children("key"))
	{
		GlobalHotkey hk;

		if (key.hasAttribute("key"))
			hk.key = key.attribute("key");

		if (key.hasAttribute("config"))
			hk.device_config = key.attribute("config");

		hotkeys.push_back(hk);
	}
	return hotkeys;
}

std::vector<GlobalHotkey> ApiSystem::getGlobalHotkeys()
{
	std::vector<GlobalHotkey> hotkeys;

	LOG(LogDebug) << "ApiSystem::getGlobalHotkeys";

	auto res = executeEnumerationScript("batocera-hotkeys");

	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "hotkeys");

	for (const auto& device : root.children("device"))
	{

		for (const auto& hotkey : device.children("hotkey"))
		{

			GlobalHotkey hk;

			if (device.hasAttribute("fancy_name"))
				hk.device_fancy_name = device.attribute("fancy_name");

			if (device.hasAttribute("config"))
				hk.device_config = device.attribute("config");

			if (hotkey.hasAttribute("key"))
				hk.key = hotkey.attribute("key");

			if (hotkey.hasAttribute("action"))
				hk.action = hotkey.attribute("action");

			hotkeys.push_back(hk);
		}
	}

	return hotkeys;
}

void ApiSystem::setGlobalHotkey(const std::string& config, const std::string& key, const std::string& action)
{
	LOG(LogDebug) << "ApiSystem::setGlobalHotkey";
	executeScript("batocera-hotkeys --set --config " + config + " --key " + key + " --action " + action);
}

void ApiSystem::removeGlobalHotkey(const std::string& config, const std::string& key)
{
	LOG(LogDebug) << "ApiSystem::removeGlobalHotkey";
	executeScript("batocera-hotkeys --remove --config " + config + " --key " + key);
}
