#include "SaveStateSelection.h"

#include "SaveStateConfigFile.h"

namespace SaveStateSelection
{
	bool hasExplicitEmulator(const SaveStateConfig* config)
	{
		return config != nullptr && !config->emulator.empty();
	}

	std::string emulatorFor(const std::string& currentEmulator, const SaveStateConfig* config)
	{
		if (!hasExplicitEmulator(config))
			return currentEmulator;

		return config->emulator;
	}

	std::string coreFor(const std::string& currentCore, const SaveStateConfig* config)
	{
		if (!hasExplicitEmulator(config))
			return currentCore;

		// An empty core means the default core of that emulator, not the core
		// selected for the emulator the game normally uses.
		return config->core;
	}
}   // namespace SaveStateSelection
