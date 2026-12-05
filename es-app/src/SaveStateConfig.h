#pragma once

#include <memory>
#include <string>
#include <vector>
#include <map>
#include <regex>

class SystemData;
class FileData;

namespace pugi
{
	class xml_node;
}

// A <core> child of an <emulator>: it can restrict the layout to one core and
// override the state directory.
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
// `autosave_file` and `autosave_image` use the {{token}} placeholders matched
// by SaveStateConfigTokens and SaveStateConfigRegex.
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

	friend class SaveStateConfigFile;
	bool matchSlotFile(const std::string& filename, std::string& romName, int& slot, std::string* extra = nullptr);
	bool matchAutoFile(const std::string& filename, std::string& romName);
	std::string getDirectory(SystemData* system);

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
	std::string getGameKey(FileData* game);

	bool racommands;

	bool equals(const std::shared_ptr<SaveStateConfig>& pOther);

	bool isDefaultConfig(SystemData* system);
	bool isActiveConfig(FileData* system);

  private:
	std::vector<SaveStateCoreConfig> coreConfigs;

	std::string directory;
	std::string defaultCoreDirectory;

	std::regex slotFileRegEx;
	std::regex autoFileRegEx;

	void SetupRegEx();
};
