#include "CustomFeatures.h"
#include "utils/StringUtil.h"

#include <utility>

void CustomFeatures::loadCore(EmulatorData& emul, pugi::xml_node coreNode, const std::string& coreName)
{
	EmulatorFeatures::Features coreFeatures = coreNode.attribute("features") ? EmulatorFeatures::parseFeatures(coreNode.attribute("features").value()) : EmulatorFeatures::Features::none;
	CustomFeatures customCoreFeatures = loadCustomFeatures(coreNode);

	if (customCoreFeatures.any([](const auto& x)
	        { return x.value == "autosave"; }))
		coreFeatures = coreFeatures | EmulatorFeatures::Features::autosave;

	bool coreFound = false;
	for (auto& core : emul.cores)
	{
		if (core.name != coreName)
			continue;

		coreFound = true;
		core.features = core.features | coreFeatures;

		for (const auto& feat : customCoreFeatures)
			core.customFeatures.push_back(feat);
	}

	if (!coreFound)
	{
		CoreData core;
		core.name = coreName;
		core.features = coreFeatures;
		core.customFeatures = std::move(customCoreFeatures);
		emul.cores.push_back(core);
	}

	loadCoreSystems(emul, coreNode, coreName);
}

void CustomFeatures::loadCoreSystems(EmulatorData& emul, pugi::xml_node coreNode, const std::string& coreName)
{
	// Systems can be grouped under <systems> or listed directly under the core.
	pugi::xml_node systemsNode = coreNode.child("systems");
	if (systemsNode == nullptr)
		systemsNode = coreNode;

	for (pugi::xml_node systemNode = systemsNode.child("system"); systemNode; systemNode = systemNode.next_sibling("system"))
	{
		if (!systemNode.attribute("name"))
			continue;

		std::string systemNames = systemNode.attribute("name").value();
		for (const auto& tmpSystemName : Utils::String::split(systemNames, ','))
			loadCoreSystem(emul, systemNode, coreName, Utils::String::trim(tmpSystemName));
	}
}

void CustomFeatures::loadCoreSystem(EmulatorData& emul, pugi::xml_node systemNode, const std::string& coreName, const std::string& systemName)
{
	EmulatorFeatures::Features systemFeatures = systemNode.attribute("features") ? EmulatorFeatures::parseFeatures(systemNode.attribute("features").value()) : EmulatorFeatures::Features::none;
	CustomFeatures customSystemFeatures = loadCustomFeatures(systemNode);

	if (customSystemFeatures.any([](const auto& x)
	        { return x.value == "autosave"; }))
		systemFeatures = systemFeatures | EmulatorFeatures::Features::autosave;

	if (systemFeatures == EmulatorFeatures::Features::none && customSystemFeatures.size() == 0)
		return;

	for (auto& core : emul.cores)
	{
		if (core.name != coreName)
			continue;

		bool systemFound = false;
		for (auto& systemFeature : core.systemFeatures)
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
			sysF.customFeatures = customSystemFeatures;
			core.systemFeatures.push_back(sysF);
		}
	}
}
