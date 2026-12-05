#include "SaveStateConfigFile.h"

#include <memory>

std::shared_ptr<SaveStateConfig> SaveStateConfig::N64()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "mupen64plus";
	config->gameKey = "n64prefix";
	config->directory = "n64";
	config->file = "{{n64prefix}}.st{{slot}}";
	config->nofileextension = false;
	config->firstslot = 0;
	config->incremental = true;
	config->SetupRegEx();
	return config;
}

std::shared_ptr<SaveStateConfig> SaveStateConfig::N64Name()
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = "mupen64plus";
	config->gameKey = "n64name";
	config->directory = "n64";
	config->file = "{{n64name}}.st{{slot}}";
	config->nofileextension = false;
	config->firstslot = 0;
	config->incremental = true;
	config->SetupRegEx();
	return config;
}
