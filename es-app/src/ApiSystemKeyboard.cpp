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

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::vector<KeyboardtopadDevice> ApiSystem::getKeyboardtopadDevices(std::string config)
{
	std::vector<KeyboardtopadDevice> devices;

	LOG(LogDebug) << "ApiSystem::getKeyboardtopadDevices";

	auto res = executeEnumerationScript("keyboardToPads --config " + Utils::String::shellQuote(config) + " --get-config");

	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "keyboardtopad");

	for (const auto& device : root.children("device"))
	{
		KeyboardtopadDevice dev;

		if (device.hasAttribute("name"))
			dev.name = device.attribute("name");

		if (device.hasAttribute("type"))
			dev.type = device.attribute("type");

		for (const auto& key : device.children("key"))
		{
			KeyboardtopadKey k;

			if (key.hasAttribute("name"))
				k.name = key.attribute("name");

			if (key.hasAttribute("value"))
				k.value = key.attribute("value");

			dev.keys.push_back(k);
		}

		devices.push_back(dev);
	}

	return devices;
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

// NOLINTNEXTLINE(performance-unnecessary-value-param)
void ApiSystem::saveKeyboardtopads(Keyboardtopad ktp, const std::vector<KeyboardtopadDevice>& ktp_devices)
{
	LOG(LogDebug) << "ApiSystem::saveKeyboardtopads";

	std::string cmd = "keyboardToPads --set --config \"" + ktp.config + "\"";
	std::string cmd_dev;

	int njoys = 0;
	int nhotkeys = 0;
	bool stopjoy = false;

	for (int d = 0; d < (int)ktp_devices.size(); d++)
	{
		bool enabled = (ktp_devices[d].name != "" || ktp_devices[d].type != "joystick") && ktp_devices[d].keys.size() > 0;

		// don't continue on joysticks if one is disabled
		if (ktp_devices[d].type == "joystick" && enabled == false && !stopjoy)
		{
			stopjoy = true;
			cmd_dev = " --device-type " + ktp_devices[d].type;
			cmd_dev += " --device-keep " + std::to_string(d);
			// printf("cmd: %s\n", (cmd + cmd_dev).c_str());
			executeScript(cmd + cmd_dev);
		}
		if (ktp_devices[d].type == "joystick" && enabled && stopjoy)
		{
			enabled = false;
		}

		if (enabled)
		{
			int ndev = 0;
			if (ktp_devices[d].type == "joystick")
				ndev = njoys;
			if (ktp_devices[d].type == "hotkeys")
				ndev = nhotkeys;

			cmd_dev = "";
			cmd_dev += " --device-number " + std::to_string(ndev);

			if (ktp_devices[d].type == "hotkeys" && ktp_devices[d].name == "")
			{
				// force a name for hotkeys
				cmd_dev += " --device-name \"ktp hotkeys\"";
			}
			else
			{
				cmd_dev += " --device-name \"" + ktp_devices[d].name + "\"";
			}
			cmd_dev += " --device-type " + ktp_devices[d].type;

			cmd_dev += " --set-values \"";
			for (unsigned int k = 0; k < ktp_devices[d].keys.size(); k++)
			{
				if (k != 0)
					// NOLINTNEXTLINE(performance-faster-string-find,performance-prefer-single-char-overloads)
					cmd_dev += ",";
				cmd_dev += ktp_devices[d].keys[k].value + "=" + ktp_devices[d].keys[k].name;
			}
			// NOLINTNEXTLINE(performance-faster-string-find,performance-prefer-single-char-overloads)
			cmd_dev += "\"";

			// printf("cmd: %s\n", (cmd + cmd_dev).c_str());
			executeScript(cmd + cmd_dev);
		}
		if (ktp_devices[d].type == "joystick")
			njoys++;
		if (ktp_devices[d].type == "hotkeys")
			nhotkeys++;
	}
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
