#pragma once

#include "SaveStateConfig.h"
#include "utils/XmlDocument.h"

#include <memory>
#include <vector>

class SystemData;

// es_savestates.cfg, that says where the emulators write their saved states
class SaveStateConfigFile
{
  public:
	// Whether the user has this file: if not, ES only knows some emulators
	static bool isEnabled();
	static std::vector<std::shared_ptr<SaveStateConfig>> getSaveStateConfigs(SystemData* system);

  private:
	SaveStateConfigFile();

	static SaveStateConfigFile* Instance();

  private:
	Utils::Xml::Document mDocument;
	Utils::Xml::Node mLayouts;   // <savestates>
};
