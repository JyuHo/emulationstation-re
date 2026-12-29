#pragma once
#ifndef ES_CORE_INPUT_CONFIG_SAVE_H
#define ES_CORE_INPUT_CONFIG_SAVE_H

// Writes the configurations of the controllers in the files es_input.cfg.

#include <string>
#include <vector>

class InputConfig;

namespace InputConfigSave
{
	void save(const std::string& file, InputConfig& config);                         // the other devices stay in the file
	void write(const std::string& file, const std::vector<InputConfig*>& configs);   // these devices only
}   // namespace InputConfigSave

#endif   // ES_CORE_INPUT_CONFIG_SAVE_H
