#pragma once

#include "SaveStateConfig.h"

#include <memory>
#include <string>
#include <vector>

class SystemData;

namespace pugi
{
	class xml_node;
}

class SaveStateConfigFile
{
  public:
	static bool isEnabled();
	static std::vector<std::shared_ptr<SaveStateConfig>> getSaveStateConfigs(SystemData* system);

  private:
	SaveStateConfigFile();
	std::shared_ptr<SaveStateConfig> getSaveStateConfig(const std::string& emulator);
	static std::shared_ptr<SaveStateConfig> readEmulator(const pugi::xml_node& node);

	static SaveStateConfigFile* Instance();

  private:
	bool mSaveStateConfigMode;
	std::map<std::string, std::shared_ptr<SaveStateConfig>> mSaveStateConfigs;
};
