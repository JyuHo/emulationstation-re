#pragma once
#ifndef ES_APP_CATALOG_PATHS_H
#define ES_APP_CATALOG_PATHS_H

#include "catalog/EmulatorCatalog.h"

#include <map>
#include <string>

// The paths of the emulator catalog, computed in Rust (rust/es-utils/src/catalog.rs), and the host probes that
// the installer keeps in C++.
namespace CatalogInstallerUtils
{
	std::string corePath(const std::string& folder, const std::string& file);
	std::string coreDownload(const std::string& downloads, const std::string& file);
	std::string coreStaging(const std::string& downloads, const std::string& id);
	std::string coreInfo(const std::string& cores, const std::string& id);
	std::string coreInfoArchive(const std::string& downloads);
	std::string emulatorDownload(const std::string& downloads, const std::string& id, const std::string& url);
	std::string emulatorStaging(const std::string& emulators, const std::string& id);
	std::string emulatorTarget(const std::string& emulators, const std::string& id);
	std::string emulatorProgram(const std::string& target, const std::string& relative);
	std::string programPattern(bool isArchive, const std::string& archiveProgram);
	void moveInstalled(std::map<std::string, catalog::InstalledItem>& emulators, const std::string& folder);
}   // namespace CatalogInstallerUtils

#endif   // ES_APP_CATALOG_PATHS_H
