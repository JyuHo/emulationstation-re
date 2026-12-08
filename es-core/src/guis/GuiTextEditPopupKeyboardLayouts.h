#pragma once

#include <string>
#include <vector>

// A keyboard layout stores four layers per row group: normal, shifted, AltGr
// and AltGr+shift. The keyboard grid reads BUTTON_LAYER_SIZE rows at a time.
// A cell marked -colspan- or -rowspan- is covered by the button on its left or
// above it.
using KeyboardLayout = std::vector<std::vector<const char*>>;

const KeyboardLayout& getUsKeyboardLayout();
const KeyboardLayout& getFrKeyboardLayout();
const KeyboardLayout& getKrKeyboardLayout();

// Resolves a system language such as "fr_CA" or "ko_KR" to its layout.
const KeyboardLayout& getKeyboardLayout(const std::string& language);
