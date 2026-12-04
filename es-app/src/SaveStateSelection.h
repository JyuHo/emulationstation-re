#pragma once

#ifndef ES_APP_SAVE_STATE_SELECTION_H
#define ES_APP_SAVE_STATE_SELECTION_H

#include <string>

struct SaveStateConfig;

// The emulator and core to use when a save state was made with another
// emulator. The default state configuration has no emulator: it means "the
// emulator the game normally uses", not "an empty emulator".
namespace SaveStateSelection
{
	bool hasExplicitEmulator(const SaveStateConfig* config);
	std::string emulatorFor(const std::string& currentEmulator, const SaveStateConfig* config);
	std::string coreFor(const std::string& currentCore, const SaveStateConfig* config);
}   // namespace SaveStateSelection

#endif
