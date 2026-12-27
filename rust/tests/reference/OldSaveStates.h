#pragma once
#ifndef ES_REFERENCE_OLD_SAVE_STATES_H
#define ES_REFERENCE_OLD_SAVE_STATES_H

#include "SaveStateLayouts.h"
#include "es_rust.h"
#include "utils/XmlNode.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

// The C++ code that es-utils/src/state_layouts.rs replaced. It receives what it asked to SystemData and to SystemConf.
namespace OldStates
{
struct SaveStateCoreConfig
{
	SaveStateCoreConfig()
	{
		enabled = true;
	}

	bool enabled;
	std::string name;
	std::string directory;
	std::string system;
};

// One layout: where the emulator writes its states, how a file name maps to a
// game key and a slot, and whether it has a quick autosave. `file`, `image`,
// `autosave_file` and `autosave_image` use the {{token}} placeholders that
// rust/es-utils/src/state_names.rs reads.
class SaveStateConfig
{
  public:
	SaveStateConfig();

	static std::shared_ptr<SaveStateConfig> Default();
	static std::shared_ptr<SaveStateConfig> Pcsx2();
	static std::shared_ptr<SaveStateConfig> Dolphin();
	static std::shared_ptr<SaveStateConfig> DuckStation();
	static std::shared_ptr<SaveStateConfig> Psp();
	static std::shared_ptr<SaveStateConfig> N64();
	static std::shared_ptr<SaveStateConfig> N64Name();
	static std::shared_ptr<SaveStateConfig> Azahar();

	bool enabled;
	std::string file;
	int romGroup;
	int slotGroup;
	int extraGroup;
	std::string image;
	bool nofileextension;
	int firstslot;
	bool autosave;
	std::string autosave_file;
	std::string autosave_image;
	bool incremental;

	std::string emulator;
	std::string core;
	std::string gameKey;   // rom, dolphin or ps2
	bool racommands;
	std::vector<SaveStateCoreConfig> coreConfigs;
	std::string directory;
	std::string defaultCoreDirectory;
};

std::vector<std::shared_ptr<SaveStateConfig>> getSaveStateConfigs(const SaveStateLayouts::System& system, const Utils::Xml::Node& savestates);

std::string command(const std::string& command, const EsStateStart& start, const std::string& fileName, const std::string& emulator, const std::string& core);
}   // namespace OldStates

#endif   // ES_REFERENCE_OLD_SAVE_STATES_H
