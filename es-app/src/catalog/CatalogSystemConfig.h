#pragma once

// The es_systems_<system>.cfg files of the emulators that the catalog installs. The rules are in Rust
// (rust/es-utils/src/system_config.rs), with what a system needs when the player does not have it.

#include "catalog/EmulatorCatalog.h"

#include <string>
#include <vector>

namespace catalog
{
	struct SystemConfigPaths
	{
		std::string configDir;                // where es_systems_<system>.cfg is written
		std::string baseConfigPath;           // SystemData::getConfigPath()
		std::string gamesPath;                // for the folders of the new systems. Empty: none is made
		std::vector<std::string> roots;       // config, exe, system config and data dirs
	};

	// Creates or updates es_systems_<system>.cfg for every system of the emulator.
	// Existing system entries are copied (path, extensions, cores...) and the
	// emulator is added to them. Returns false on the first file it cannot write.
	bool writeSystemConfigs(const Emulator& emulator, const InstalledItem& item,
		const SystemConfigPaths& paths, std::string* error = nullptr);

	// Removes the emulator from every es_systems_*.cfg of configDir. A generated
	// file left without any catalog emulator is deleted; user files are kept.
	bool removeSystemConfigs(const std::string& emulatorId, const std::string& configDir,
		std::string* error = nullptr);
}   // namespace catalog
