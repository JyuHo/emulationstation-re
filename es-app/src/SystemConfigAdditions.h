#pragma once
#ifndef ES_APP_SYSTEM_CONFIG_ADDITIONS_H
#define ES_APP_SYSTEM_CONFIG_ADDITIONS_H

// Where the files that add to es_systems.cfg and to es_features.cfg are.

#include <string>
#include <vector>

namespace SystemConfigFile
{
	// In all the folders of the configuration: es_systems_*.cfg, or es_features_*.cfg
	std::vector<std::string> findAdditions(const std::string& prefix);
}   // namespace SystemConfigFile

#endif   // ES_APP_SYSTEM_CONFIG_ADDITIONS_H
