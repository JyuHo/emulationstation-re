#pragma once

// Downloads and installs what the emulator catalog offers, without root:
//
//   AppImage and archive emulators  Paths::getEmulatorsPath()/<id>/
//   Flatpak emulators               flatpak install --user
//   libretro cores and .info files  Paths::getCoresPath()/
//   what ES installed               Paths::getEmulatorsPath()/installed.json
//
// On Linux these are $XDG_DATA_HOME/emulationstation/{emulators,cores}; on Windows portable they are
// emulators\standalone and emulators\cores next to emulationstation.exe.
//
// installed.json is also how es-launcher finds what the catalog installed.
// Install and uninstall calls are made from the ContentInstaller thread, one at a time.

// The calls never throw. The installer is in Rust: rust/es-utils/src/catalog_installer

#include "catalog/EmulatorCatalog.h"

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class CatalogInstaller
{
public:
	using Progress = std::function<void(const std::string&)>;
	using Result = std::pair<std::string, int>; // message, 0 on success (like ApiSystem)

	// Downloads catalog.json. Falls back to the copy of the last successful download when
	// offline, so that what is installed can still be listed and removed.
	static std::optional<catalog::Catalog> fetchCatalog(std::string* error = nullptr);

	static catalog::Installed loadInstalled();
	// When the folder of ES was moved, before ES reads es_systems_*.cfg: they have the paths of the emulators
	static void followMovedFolder();

	static bool isFlatpakAvailable();
	// "System" when it was not ES that installed it
	static catalog::State state(const catalog::Emulator& emulator, const catalog::Installed& installed);
	static catalog::State state(const catalog::Core& core, const catalog::Installed& installed);

	static Result installEmulator(const std::string& id, const Progress& progress = nullptr);
	// Some keep their settings, and even their saves, in their own folder
	static bool hasOwnFiles(const std::string& id);
	static Result uninstallEmulator(const std::string& id, bool keepsOwnFiles, const Progress& progress = nullptr);
	// Windows: the installed emulator needs Microsoft Visual C++, that this computer does not have
	static bool lacksVisualCpp(const std::string& id);
	static Result installVisualCpp(const Progress& progress = nullptr);
	static Result installCore(const std::string& id, const Progress& progress = nullptr);
	static Result uninstallCore(const std::string& id, const Progress& progress = nullptr);
};
