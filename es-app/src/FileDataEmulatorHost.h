#pragma once
#ifndef ES_APP_FILE_DATA_EMULATOR_HOST_H
#define ES_APP_FILE_DATA_EMULATOR_HOST_H

#include <string>
#include <vector>

struct EmulatorData;

// Whether the emulator and core of a game accept its extension, decided by Rust.
bool fileExtensionCompatible(const std::string& path, const std::string& emulator, const std::string& core,
    const std::vector<EmulatorData>& emulators);

#endif   // ES_APP_FILE_DATA_EMULATOR_HOST_H
