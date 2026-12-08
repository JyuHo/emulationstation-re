#include "SaveStateConfigFile.h"

#include <memory>

std::shared_ptr<SaveStateConfig> SaveStateConfig::Azahar()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "azahar";
	config->gameKey = "3ds";
	config->directory = "3ds/azahar-emu/states";
	config->file = "{{3dsprogramid}}.{{slot2d}}.cst";
	config->nofileextension = false;
	config->firstslot = 1;
	config->incremental = true;
	config->SetupRegEx();
	return config;
}
