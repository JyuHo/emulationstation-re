#include "CustomFeatures.h"
#include "utils/StringUtil.h"

#include <utility>

void CustomFeatures::loadEmulatorSystems(EmulatorData& emul, pugi::xml_node emulator)
{
	// Emulator-level systems complement the systems declared below each core;
	// the <systems> wrapper is optional.
	pugi::xml_node systemsNode = emulator.child("systems");
	if (systemsNode == nullptr)
		systemsNode = emulator;

	for (pugi::xml_node systemNode = systemsNode.child("system"); systemNode; systemNode = systemNode.next_sibling("system"))
	{
		if (!systemNode.attribute("name"))
			continue;

		std::string systemNames = systemNode.attribute("name").value();
		for (const auto& tmpSystemName : Utils::String::split(systemNames, ','))
			loadEmulatorSystem(emul, systemNode, Utils::String::trim(tmpSystemName));
	}
}

void CustomFeatures::loadEmulatorSystem(EmulatorData& emul, pugi::xml_node systemNode, const std::string& systemName)
{
	EmulatorFeatures::Features systemFeatures = systemNode.attribute("features") ? EmulatorFeatures::parseFeatures(systemNode.attribute("features").value()) : EmulatorFeatures::Features::none;
	CustomFeatures customSystemFeatures = loadCustomFeatures(systemNode);

	bool systemFound = false;
	for (auto& systemFeature : emul.systemFeatures)
	{
		if (systemFeature.name != systemName)
			continue;

		systemFound = true;
		systemFeature.features = systemFeature.features | systemFeatures;

		for (const auto& feat : customSystemFeatures)
			systemFeature.customFeatures.push_back(feat);
	}

	if (!systemFound)
	{
		SystemFeature sysF;
		sysF.name = systemName;
		sysF.features = systemFeatures;
		sysF.customFeatures = std::move(customSystemFeatures);
		emul.systemFeatures.push_back(sysF);
	}
}
