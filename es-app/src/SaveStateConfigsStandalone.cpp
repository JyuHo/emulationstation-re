#include "SaveStateConfigFile.h"

#include <memory>

std::shared_ptr<SaveStateConfig> SaveStateConfig::DuckStation()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "duckstation";
	config->gameKey = "ps1";
	config->directory = "{{system}}/duckstation";
	config->file = "{{ps1serial}}_{{slot0}}.sav";
	config->image = "{{ps1serial}}_{{slot0}}.sav.png";
	config->nofileextension = false;
	config->firstslot = 1;
	config->romGroup = 1;
	config->slotGroup = 2;
	config->incremental = true;
	config->autosave = true;
	config->autosave_file = "{{ps1serial}}_resume.sav";
	config->autosave_image = "{{ps1serial}}_resume.sav.png";
	config->racommands = false;
	config->SetupRegEx();
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::Psp()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "ppsspp";
	config->gameKey = "psp";
	config->directory = "psp/PPSSPP_STATE";
	config->file = "{{pspprefix}}_{{slot0}}.ppst";
	config->image = "{{pspprefix}}_{{slot0}}.jpg";
	config->nofileextension = false;
	config->firstslot = 0;
	config->incremental = true;
	config->SetupRegEx();
	return config;
}
