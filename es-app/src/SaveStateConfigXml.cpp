#include "SaveStateConfigFile.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "Paths.h"
#include "Log.h"

#include <pugixml.hpp>

// The user configuration wins over the bundled one. A missing or malformed
// file leaves the built-in layouts active instead of disabling indexing.
SaveStateConfigFile::SaveStateConfigFile()
{
	mSaveStateConfigMode = false;

	std::string path = Paths::getConfigPath() + "/es_savestates.cfg";
	if (!Utils::FileSystem::exists(path))
		path = Paths::getEmulationStationPath() + "/es_savestates.cfg";
	if (!Utils::FileSystem::exists(path))
		return;

	pugi::xml_document doc;
	pugi::xml_parse_result res = doc.load_file(WINSTRINGW(path).c_str());

	if (!res)
	{
		LOG(LogError) << "Could not parse es_savestates.cfg file!";
		LOG(LogError) << res.description();
		return;
	}

	pugi::xml_node savestates = doc.child("savestates");
	if (!savestates)
	{
		LOG(LogError) << "es_savestates.cfg is missing the <savestates> tag!";
		return;
	}

	mSaveStateConfigMode = true;

	for (pugi::xml_node emulatorNode = savestates.first_child(); emulatorNode; emulatorNode = emulatorNode.next_sibling())
	{
		if (emulatorNode.name() == std::string("emulator"))
		{
			auto emul = readEmulator(emulatorNode);
			if (emul != nullptr)
				mSaveStateConfigs[emul->emulator] = emul;
		}
	}

	for (const auto& kv : mSaveStateConfigs)
		kv.second->SetupRegEx();
}

std::shared_ptr<SaveStateConfig> SaveStateConfigFile::getSaveStateConfig(const std::string& emulator)
{
	auto it = mSaveStateConfigs.find(emulator);
	if (it != mSaveStateConfigs.cend() && it->second->enabled)
		return it->second;

	return nullptr;
}
