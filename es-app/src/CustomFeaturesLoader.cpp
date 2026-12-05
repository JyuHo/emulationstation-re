#include "CustomFeatures.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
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

	pugi::xml_document doc;
	pugi::xml_parse_result res = doc.load_file(WINSTRINGW(path).c_str());

	if (!res)
	{
		LOG(LogError) << "Could not parse es_features.cfg file!";
		LOG(LogError) << res.description();
		return false;
	}

	pugi::xml_node systemList = doc.child("features");
	if (!systemList)
	{
		LOG(LogError) << "es_features.cfg is missing the <features> tag!";
		return false;
	}

	loadAdditionnalFeatures(systemList);

	// Shared features are parsed first because both the global features and the
	// references found on emulators/cores/systems resolve against them.
	pugi::xml_node sharedFeatures = systemList.child("sharedFeatures");
	if (sharedFeatures)
		SharedFeatures = loadCustomFeatures(sharedFeatures);

	pugi::xml_node globalFeatures = systemList.child("globalFeatures");
	if (globalFeatures)
	{
		GlobalFeatures = loadCustomFeatures(globalFeatures);
		GlobalFeatures.sort();
	}

	FeaturesLoaded = true;

	for (pugi::xml_node emulator = systemList.child("emulator"); emulator; emulator = emulator.next_sibling("emulator"))
	{
		if (emulator.attribute("name"))
			loadEmulator(emulator);
	}

	return true;
}

void CustomFeatures::loadEmulator(pugi::xml_node emulator)
{
	std::string emulatorNames = emulator.attribute("name").value();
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
