#pragma once
#ifndef ES_REFERENCE_OLD_GAME_PROPERTIES_H
#define ES_REFERENCE_OLD_GAME_PROPERTIES_H

// The C++ code of FileData::getProperty that es-utils/src/game_properties.rs replaced.

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <string>
#include <variant>

namespace old_properties
{
	inline std::string nameShort(const std::string& name)
	{
		for (int i = 0; i < (int)name.size(); i++)
			if (name[i] == '(' || name[i] == '[')
				return name.substr(0, i);

		return name;
	}

	inline std::string nameExtra(const std::string& name)
	{
		for (int i = 0; i < (int)name.size(); i++)
			if (name[i] == '(' || name[i] == '[')
				return name.substr(i);

		return "";
	}

	// Math::clamp and Math::round
	inline float clamp(const float min, const float max, const float num)
	{
		return std::max(std::min(num, max), min);
	}

	inline float round(const float num)
	{
		return (float)(int)(num + 0.5);
	}

	inline int stars(const std::string& rating)
	{
		return (int)round(clamp(0.0f, 1.0f, es_text_to_float(Utils::RustText::view(rating))) * 5.0);
	}

	inline std::variant<int, std::string> playerCount(const std::string& value)
	{
		auto split = value.rfind('+');
		if (split != std::string::npos)
			return value.substr(0, split);

		split = value.rfind('-');
		if (split != std::string::npos)
			return value.substr(split + 1);

		return (int)clamp(1, 9, es_text_to_integer(Utils::RustText::view(value)));
	}
}   // namespace old_properties

#endif   // ES_REFERENCE_OLD_GAME_PROPERTIES_H
