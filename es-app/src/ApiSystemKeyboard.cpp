// Keyboard-to-pad profiles. Only the entries changed by the editor are saved; a device that cannot be identified keeps its mapping.
#include "ApiSystem.h"
#include "ApiSystemXml.h"
#include "Log.h"
#include "utils/StringUtil.h"

std::vector<Keyboardtopad> ApiSystem::getKeyboardtopads()
{
	std::vector<Keyboardtopad> keyboardtopads;

	LOG(LogDebug) << "ApiSystem::getKeyboardtopads";

	auto res = executeEnumerationScript("keyboardToPads --search");

	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "keyboardtopads");

	for (const auto& device : root.children("device"))
	{
		Keyboardtopad ktp;

		if (device.hasAttribute("name"))
			ktp.name = device.attribute("name");

		if (device.hasAttribute("config"))
			ktp.config = device.attribute("config");

		if (device.hasAttribute("device"))
			ktp.device_path = device.attribute("device");

		keyboardtopads.push_back(ktp);
	}

	return keyboardtopads;
}

std::string ApiSystem::getKeyboardtopadConfig(const std::string& config)
{
	LOG(LogDebug) << "ApiSystem::getKeyboardtopadConfig";
	return Utils::String::join(executeEnumerationScript("keyboardToPads --config " + Utils::String::shellQuote(config) + " --get-config"), "\n");
}

void ApiSystem::runKeyboardtopadCommand(const std::string& command)
{
	LOG(LogDebug) << "ApiSystem::runKeyboardtopadCommand";
	executeScript(command);
}

std::vector<KeyboardtopadKey> ApiSystem::getKeyboardtopadKeyValues()
{
	std::vector<KeyboardtopadKey> hotkeys;

	LOG(LogDebug) << "ApiSystem::getKeyboardtopadValues";

	auto res = executeEnumerationScript("batocera-hotkeys --values");

	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "mapping");

	for (const auto& key : root.children("key"))
	{
		KeyboardtopadKey vkey;

		if (key.hasAttribute("name"))
		{
			vkey.name = key.attribute("name");
		}

		if (key.hasAttribute("evcode"))
		{
			vkey.value = key.attribute("evcode");
		}

		hotkeys.push_back(vkey);
	}

	return hotkeys;
}

std::string ApiSystem::detectEvKey(const std::string& device_path)
{
	std::string vkey = "";

	LOG(LogDebug) << "ApiSystem::detectEvKey";

	auto res = executeEnumerationScript("batocera-hotkeys --detect --count 1 --nowait --evformat --device " + Utils::String::shellQuote(device_path));

	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "keys");

	for (const auto& key : root.children("key"))
	{
		if (key.hasAttribute("key"))
			vkey = key.attribute("key");
	}

	return vkey;
}
