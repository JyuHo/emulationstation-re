#pragma once
#ifndef ES_CORE_INPUT_CONFIG_FILE_H
#define ES_CORE_INPUT_CONFIG_FILE_H

// The configurations of the controllers in the files es_input.cfg.

#include "utils/XmlNode.h"

#include <string>

namespace InputConfigFile
{
	// The configuration of this device: the same name and GUID, or the same GUID without the checksum of SDL
	Utils::Xml::Node find(const Utils::Xml::Node& root, const std::string& guid, const std::string& name);

	// One with the same GUID, or else with the same name
	Utils::Xml::Node findApproximate(const Utils::Xml::Node& root, const std::string& guid, const std::string& name);

	// The one of Batocera for this pad: the same GUID and name if possible, or else the same GUID
	Utils::Xml::Node findBatocera(const Utils::Xml::Node& root, const std::string& guid, const std::string& name);
}   // namespace InputConfigFile

#endif   // ES_CORE_INPUT_CONFIG_FILE_H
