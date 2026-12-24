#pragma once
#ifndef ES_REFERENCE_CATALOG_SYSTEM_CONFIG_H
#define ES_REFERENCE_CATALOG_SYSTEM_CONFIG_H

#include "catalog/CatalogSystemConfig.h"

#include <string>

// The C++ code that es-utils/src/system_config.rs replaced.
namespace OldCatalog
{
	bool writeSystemConfigs(const catalog::Emulator& emulator, const catalog::InstalledItem& item, const catalog::SystemConfigPaths& paths, std::string* error);
	bool removeSystemConfigs(const std::string& emulatorId, const std::string& configDir, std::string* error);
}   // namespace OldCatalog

#endif   // ES_REFERENCE_CATALOG_SYSTEM_CONFIG_H
