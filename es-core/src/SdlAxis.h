#pragma once

#include "utils/StringUtil.h"

#include <string>

// An axis in a mapping of SDL
struct SdlAxis
{
	int id;
	// 1, or -1 for an axis that goes the other way
	int direction;
};

// Reads what follows the `a` of an axis: `2`, or `2~` when the pad reports the axis inverted
inline SdlAxis readSdlAxis(const std::string& text)
{
	if (!text.empty() && text.back() == '~')
		return { Utils::String::toInteger(text.substr(0, text.size() - 1)), -1 };

	return { Utils::String::toInteger(text), 1 };
}
