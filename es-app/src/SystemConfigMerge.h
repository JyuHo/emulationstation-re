#pragma once
#ifndef ES_APP_SYSTEM_CONFIG_MERGE_H
#define ES_APP_SYSTEM_CONFIG_MERGE_H

// How the systems of es_systems_*.cfg change those of es_systems.cfg.

#include "utils/XmlNode.h"

#include <string>

namespace SystemConfigFile
{
	// The first system with this name, if there is one
	Utils::Xml::Node findSystem(const Utils::Xml::Node& systems, const std::string& name);

	// Adds the systems of an additional file. For one that is already there, each tag that has a value replaces
	// the old one, an empty tag removes it, and the other tags stay
	void merge(Utils::Xml::Node& systems, const Utils::Xml::Node& additional);
}   // namespace SystemConfigFile

#endif   // ES_APP_SYSTEM_CONFIG_MERGE_H
