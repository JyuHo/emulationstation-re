#pragma once

#include <memory>
#include <string>
#include <vector>

struct EsState;
class SystemData;
class FileData;

// One layout: where the emulator writes its states, how a file name maps to a
// game key and a slot, and whether it has a quick autosave. `file`, `image`,
// `autosave_file` and `autosave_image` use the {{token}} placeholders that
// rust/es-utils/src/state_names.rs reads. SaveStateLayouts gives them.
class SaveStateConfig
{
  public:
	SaveStateConfig();

	// What the name of a file tells. False, without a call, if it is not a state of this emulator
	bool readFile(const std::string& filename, void* out, void (*set)(void* out, const EsState* state)) const;
	bool matchSlotFile(const std::string& filename, std::string& romName, int& slot, std::string* extra = nullptr) const;
	bool matchAutoFile(const std::string& filename, std::string& romName) const;
	std::string getDirectory(SystemData* system);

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
	std::string getGameKey(FileData* game);

	bool racommands;

	bool equals(const std::shared_ptr<SaveStateConfig>& pOther);

	bool isDefaultConfig(SystemData* system);
	bool isActiveConfig(FileData* system);

	std::string directory;   // with {{system}}, {{emulator}} and {{core}}: see getDirectory
};
