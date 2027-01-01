#pragma once
#ifndef ES_APP_SYSTEM_DATA_EMULATOR_HOST_H
#define ES_APP_SYSTEM_DATA_EMULATOR_HOST_H

#include <vector>

struct EmulatorData;
struct SystemEnvironmentData;

// The emulator count rules of a system, decided by Rust.
bool systemHasEmulatorSelection(bool isCollection, bool ignoresPlatform, const std::vector<EmulatorData>& emulators);
bool systemExtractsHashesFromArchives(const SystemEnvironmentData* environment);

#endif   // ES_APP_SYSTEM_DATA_EMULATOR_HOST_H
