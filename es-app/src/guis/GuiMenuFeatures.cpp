#include "guis/GuiMenuInternal.h"

// Custom feature rows: dispatch and inheritance of their values.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::addFeatureItem(Window* window, GuiSettings* settings, const CustomFeature& feat, const std::string& configName, const std::string& system, const std::string& emulator, const std::string& core)
{
	if (feat.preset == "hidden")
		return;

	// The decoration preset is RetroArch's, or the experimental external overlay for PCSX2, Dolphin and DuckStation.
	if ((feat.preset == "decorations" || feat.preset == "bezel") && configName != "global" &&
	    !GuiMenuInternal::isRetroArchEmulator(emulator) && !(GuiMenuInternal::isStandaloneBezelEmulator(emulator) && GameBezel::isEnabled()))
		return;

	FeatureContext context;
	context.window = window;
	context.settings = settings;
	context.configName = configName;
	context.system = system;
	context.emulator = emulator;
	context.core = core;

	std::string storageName = getFeatureStorageName(configName, feat.value);

	if (feat.preset == "input" || feat.preset == "password" || feat.preset == "image" || feat.preset == "video" ||
	    feat.preset == "folder" || feat.preset == "document" || feat.preset == "files")
	{
		addFeatureTextField(context, feat, storageName);
		return;
	}

	std::string storedValue = SystemConf::getInstance()->get(storageName);
	std::string inheritedValue = getInheritedFeatureValue(storageName, storedValue);

	if (feat.preset == "switch" || feat.preset == "switch_default_off" || feat.preset == "switchauto" ||
	    feat.preset == "switchon" || feat.preset == "switch_default_on" || feat.preset == "switchoff" ||
	    feat.preset == "switch_default_off_reverse_value")
	{
		addFeatureSwitchField(context, feat, storageName, storedValue);
		return;
	}

	if (feat.preset == "slider" || feat.preset == "sliderauto")
	{
		addFeatureSliderField(context, feat, storageName, storedValue);
		return;
	}

	addFeatureChoiceField(context, feat, storageName, storedValue, inheritedValue);
}

std::string GuiMenuPages::getFeatureStorageName(const std::string& configName, const std::string& value)
{
	std::string storageName = configName + "." + value;

	if (configName == "global" && Utils::String::startsWith(value, configName + "."))
		storageName = value;

	return storageName;
}

std::string GuiMenuPages::getInheritedFeatureValue(const std::string& storageName, const std::string& storedValue)
{
	std::string inheritedValue;

	if (Utils::String::startsWith(storageName, "global."))
		return inheritedValue;

	std::string systemSetting = storageName;

	bool querySystemSetting = false;

	// Look if we are using a "per-game" setting, then compute the system setting name
	auto gameInfoStart = storageName.find("[\"");
	if (gameInfoStart != std::string::npos)
	{
		auto gameInfoEnd = storageName.find("\"]");
		if (gameInfoEnd != std::string::npos)
		{
			systemSetting = storageName.substr(0, gameInfoStart) + storageName.substr(gameInfoEnd + 2);
			querySystemSetting = true;
		}
	}

	// First find the global option
	auto dotPos = systemSetting.find('.');
	if (dotPos != std::string::npos)
	{
		std::string globalSetting = "global." + systemSetting.substr(dotPos + 1);
		std::string globalStoredValue = SystemConf::getInstance()->get(globalSetting);
		if (!globalStoredValue.empty() && globalStoredValue != "auto" && globalStoredValue != storedValue)
			inheritedValue = globalStoredValue;
	}

	// Then take the system option
	if (querySystemSetting)
	{
		std::string systemStoredValue = SystemConf::getInstance()->get(systemSetting);
		if (!systemStoredValue.empty() && systemStoredValue != "auto" && systemStoredValue != storedValue)
			inheritedValue = systemStoredValue;
	}

	return inheritedValue;
}
