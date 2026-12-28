#pragma once
#ifndef ES_CORE_INPUT_CONFIG_LOAD_H
#define ES_CORE_INPUT_CONFIG_LOAD_H

// The configurations of the controllers in the files es_input.cfg.

#include <string>

class InputConfig;

namespace es::launcher
{
	class EvdevLayout;
}

namespace InputConfigLoad
{
	// Gives its configuration to a device: the one with the same name and GUID, or the same GUID without the checksum of
	// SDL. isApproximate: or else one with the same GUID, or the same name. False if there is none
	bool read(const std::string& file, InputConfig& config, bool isApproximate);

	// The one of Batocera for this pad: the same GUID and name if possible, or else the same GUID
	bool readBatocera(const std::string& file, InputConfig& config, const es::launcher::EvdevLayout& layout);
}   // namespace InputConfigLoad

#endif   // ES_CORE_INPUT_CONFIG_LOAD_H
