#include "CustomFeatures.h"
#include "utils/StringUtil.h"

#include <utility>

void CustomFeatures::loadEmulatorSystems(EmulatorData& emul, const Utils::Xml::Node& emulator)
{
	// Emulator-level systems complement the systems declared below each core;
	// the <systems> wrapper is optional.
	Utils::Xml::Node systemsNode = emulator.child("systems");
	if (!systemsNode)
		systemsNode = emulator;

	for (const auto& systemNode : systemsNode.children("system"))
	{
		if (!systemNode.hasAttribute("name"))
			continue;

		std::string systemNames = systemNode.attribute("name");
		for (const auto& tmpSystemName : Utils::String::split(systemNames, ','))
			loadEmulatorSystem(emul, systemNode, Utils::String::trim(tmpSystemName));
	}
}

void CustomFeatures::loadEmulatorSystem(EmulatorData& emul, const Utils::Xml::Node& systemNode, const std::string& systemName)
{
	EmulatorFeatures::Features systemFeatures = systemNode.hasAttribute("features") ? EmulatorFeatures::parseFeatures(systemNode.attribute("features")) : EmulatorFeatures::Features::none;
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
