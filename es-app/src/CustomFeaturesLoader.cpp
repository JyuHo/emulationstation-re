#include "CustomFeatures.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"
#include "Log.h"
#include "Paths.h"

bool CustomFeatures::loadEsFeaturesFile()
{
	EmulatorFeatures.clear();
	FeaturesLoaded = false;

	GlobalFeatures.clear();
	SharedFeatures.clear();

	std::string path = Paths::findSystemFile("es_features.cfg");
	if (path.empty())
		return false;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(path, error))
	{
		LOG(LogError) << "Could not parse es_features.cfg file!";
		LOG(LogError) << error;
		return false;
	}

	Utils::Xml::Node systemList = doc.root().child("features");
	if (!systemList)
	{
		LOG(LogError) << "es_features.cfg is missing the <features> tag!";
		return false;
	}

	loadAdditionnalFeatures(systemList);

	// Shared features are parsed first because both the global features and the
	// references found on emulators/cores/systems resolve against them.
	Utils::Xml::Node sharedFeatures = systemList.child("sharedFeatures");
	if (sharedFeatures)
		SharedFeatures = loadCustomFeatures(sharedFeatures);

	Utils::Xml::Node globalFeatures = systemList.child("globalFeatures");
	if (globalFeatures)
	{
		GlobalFeatures = loadCustomFeatures(globalFeatures);
		GlobalFeatures.sort();
	}

	FeaturesLoaded = true;

	for (const auto& emulator : systemList.children("emulator"))
	{
		if (emulator.hasAttribute("name"))
			loadEmulator(emulator);
	}

	return true;
}

void CustomFeatures::loadEmulator(const Utils::Xml::Node& emulator)
{
	std::string emulatorNames = emulator.attribute("name");
	for (const auto& tmpName : Utils::String::split(emulatorNames, ','))
	{
		std::string emulatorName = Utils::String::trim(tmpName);

		auto it = EmulatorFeatures.find(emulatorName);
		if (it == EmulatorFeatures.cend())
		{
			EmulatorData emul;
			emul.name = emulatorName;
			it = EmulatorFeatures.emplace(emulatorName, emul).first;
		}

		auto& emul = it->second;
		if (emul.name != emulatorName)
			continue;

		// Emulator capabilities, then its cores and the systems declared either
		// directly on the emulator or below each core.
		loadEmulatorFeatures(emul, emulator);
		loadEmulatorCores(emul, emulator);
		loadEmulatorSystems(emul, emulator);
	}
}
