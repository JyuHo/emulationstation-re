#pragma once
#ifndef ES_APP_SYSTEM_CONFIG_FILE_H
#define ES_APP_SYSTEM_CONFIG_FILE_H

// The files es_systems.cfg and es_systems_*.cfg, that say where the games of each system are and how they start.

#include "utils/XmlDocument.h"

#include <string>

namespace SystemConfigFile
{
	// Reads a file, and gives its <systemList>. Logs an error and gives no element if it is not right
	Utils::Xml::Node read(Utils::Xml::Document& document, const std::string& path);

	// Adds the systems of an additional file. For one that is already there, each tag that has a value replaces
	// the old one, an empty tag removes it, and the other tags stay
	void merge(Utils::Xml::Node& systems, const Utils::Xml::Node& additional);
}   // namespace SystemConfigFile

#endif   // ES_APP_SYSTEM_CONFIG_FILE_H
