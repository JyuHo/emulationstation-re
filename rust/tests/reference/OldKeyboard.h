// The keyboard mapping files on rapidjson, used by the parity tests only.
#pragma once

#include "KeyboardMapping.h"

KeyMappingFile loadOldKeyboard(const std::string& fileName);
std::string oldKeyboardText(const KeyMappingFile& file);
