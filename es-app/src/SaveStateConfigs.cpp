#include "SaveStateConfigFile.h"

#include <cstdlib>
#include <memory>

std::shared_ptr<SaveStateConfig> SaveStateConfig::Pcsx2()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "pcsx2";
	config->core = "pcsx2";
	config->gameKey = "ps2";
	config->directory = "{{system}}/pcsx2/sstates";
	config->file = "{{ps2serial}} ({{crc}}).{{slot00}}.p2s";
	config->nofileextension = false;
	config->firstslot = 0;
	config->romGroup = 1;
	config->slotGroup = 3;
	config->extraGroup = 2;
	config->incremental = false;
	config->autosave = false;
	config->racommands = false;
	config->SetupRegEx();
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::Dolphin()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "dolphin";
	config->core = "dolphin";
	config->gameKey = "dolphin";
	config->directory = "dolphin/StateSaves";
	config->file = "{{dolphinid}}.s{{slot00}}";
	config->image = "";
	config->nofileextension = false;
	config->firstslot = 0;
	config->romGroup = 1;
	config->slotGroup = 2;
	config->incremental = false;
	config->autosave = true;
	config->autosave_file = "{{dolphinid}}.sav";
	config->autosave_image = "";
	config->racommands = false;
	config->SetupRegEx();
	return config;
}
