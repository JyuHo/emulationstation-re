#include "CustomFeatures.h"
#include "utils/StringUtil.h"

void CustomFeatures::loadEmulatorFeatures(EmulatorData& emul, const Utils::Xml::Node& emulator)
{
	EmulatorFeatures::Features emulatorFeatures = EmulatorFeatures::Features::none;
	CustomFeatures customEmulatorFeatures = loadCustomFeatures(emulator);

	// A shared autosave feature is reported even when the emulator also
	// declares its own feature list.
	if (customEmulatorFeatures.any([](const auto& x)
	        { return x.value == "autosave"; }))
		emulatorFeatures = emulatorFeatures | EmulatorFeatures::Features::autosave;

	if (!emulator.hasAttribute("features") && customEmulatorFeatures.size() == 0)
		return;

	if (emulator.hasAttribute("features"))
		emulatorFeatures = EmulatorFeatures::parseFeatures(emulator.attribute("features"));

	emul.features = emul.features | emulatorFeatures;
	for (const auto& feat : customEmulatorFeatures)
		emul.customFeatures.push_back(feat);
}

void CustomFeatures::loadEmulatorCores(EmulatorData& emul, const Utils::Xml::Node& emulator)
{
	// The <cores> wrapper is optional: without it, <core> nodes sit directly
	// below the <emulator> element.
	Utils::Xml::Node coresNode = emulator.child("cores");
	if (!coresNode)
		coresNode = emulator;

	for (const auto& coreNode : coresNode.children("core"))
	{
		if (!coreNode.hasAttribute("name"))
			continue;

		std::string coreNames = coreNode.attribute("name");
		for (const auto& tmpCoreName : Utils::String::split(coreNames, ','))
			loadCore(emul, coreNode, Utils::String::trim(tmpCoreName));
	}
}
