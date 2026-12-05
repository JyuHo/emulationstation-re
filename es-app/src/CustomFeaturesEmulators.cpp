#include "CustomFeatures.h"
#include "utils/StringUtil.h"

void CustomFeatures::loadEmulatorFeatures(EmulatorData& emul, pugi::xml_node emulator)
{
	EmulatorFeatures::Features emulatorFeatures = EmulatorFeatures::Features::none;
	CustomFeatures customEmulatorFeatures = loadCustomFeatures(emulator);

	// A shared autosave feature is reported even when the emulator also
	// declares its own feature list.
	if (customEmulatorFeatures.any([](const auto& x)
	        { return x.value == "autosave"; }))
		emulatorFeatures = emulatorFeatures | EmulatorFeatures::Features::autosave;

	if (!emulator.attribute("features") && customEmulatorFeatures.size() == 0)
		return;

	if (emulator.attribute("features"))
		emulatorFeatures = EmulatorFeatures::parseFeatures(emulator.attribute("features").value());

	emul.features = emul.features | emulatorFeatures;
	for (const auto& feat : customEmulatorFeatures)
		emul.customFeatures.push_back(feat);
}

void CustomFeatures::loadEmulatorCores(EmulatorData& emul, pugi::xml_node emulator)
{
	// The <cores> wrapper is optional: without it, <core> nodes sit directly
	// below the <emulator> element.
	pugi::xml_node coresNode = emulator.child("cores");
	if (coresNode == nullptr)
		coresNode = emulator;

	for (pugi::xml_node coreNode = coresNode.child("core"); coreNode; coreNode = coreNode.next_sibling("core"))
	{
		if (!coreNode.attribute("name"))
			continue;

		std::string coreNames = coreNode.attribute("name").value();
		for (const auto& tmpCoreName : Utils::String::split(coreNames, ','))
			loadCore(emul, coreNode, Utils::String::trim(tmpCoreName));
	}
}
